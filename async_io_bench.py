#!/usr/bin/env python3
"""Live v4.3 Async I/O & Compiler Speed benchmark for Nomancry (nc).

Measures:
1. Direct `await foo(args)` zero-hop fast path (20,000 calls, median of 3 runs)
2. `http_server` O(1) epoll/kqueue concurrency with 500 and 2,000 idle keep-alive
   connections + 16 active keep-alive workers (4,000 requests/run, median of 3 runs)
3. Default dev build (`-O0`) vs `--release` (`-O2`) compile time on an HTTP server app

Writes machine-readable results to `async_io_results.json`.
"""

import json
import os
import platform
import shutil
import socket
import statistics
import subprocess
import sys
import tempfile
import time

NC_BIN = os.environ.get("NC_BIN", "nc")
CC_BIN = os.environ.get("CC", "gcc")

AWAIT_SRC = """mod bench_await

async fn compute(x: i64) -> i64 {
    return (x * 3 + 7) % 1000003
}

fn main() uses [IO] {
    let mut acc: i64 = 0
    let mut i: i64 = 0
    while i < 20000 {
        let v = await compute(i)
        acc = acc + v
        i = i + 1
    }
    print(f"{acc}")
}
"""

HTTP_SRC = """mod bench_http
import http_server

fn main() uses [IO, Net.Listen] {
    match httpd_listen("127.0.0.1", 0) {
        Ok(srv) => {
            let port = httpd_port(srv)
            print(f"PORT={port}")
            let mut cfg = server_config()
            cfg.workers = 4
            cfg.max_connections = 4096
            cfg.idle_timeout_ms = 60000
            cfg.max_requests_per_connection = 100000
            let _ = httpd_serve(srv, cfg, fn(req: Request) -> Response {
                return text_response(200, "ok")
            })
        }
        Err(e) => print(e),
    }
}
"""

LOAD_GEN_C = r"""
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static const char REQ[] = "GET /ping HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n";
static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}
static int connect_to(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr*)&a, sizeof(a)) != 0) { close(fd); return -1; }
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    return fd;
}
static int do_req(int fd) {
    char buf[512];
    size_t sent = 0, req_len = sizeof(REQ) - 1;
    while (sent < req_len) {
        ssize_t w = send(fd, REQ + sent, req_len - sent, 0);
        if (w <= 0) return -1;
        sent += (size_t)w;
    }
    size_t got = 0;
    while (got < sizeof(buf) - 1) {
        ssize_t r = recv(fd, buf + got, sizeof(buf) - 1 - got, 0);
        if (r <= 0) return -1;
        got += (size_t)r;
        buf[got] = '\0';
        if (strstr(buf, "\r\n\r\nok") != NULL) return 0;
    }
    return -1;
}
typedef struct { int port; int reqs; double* lats; } worker_arg;
static void* worker_fn(void* p) {
    worker_arg* a = (worker_arg*)p;
    int fd = connect_to(a->port);
    if (fd < 0) return NULL;
    for (int i = 0; i < a->reqs; i++) {
        double t0 = now_ms();
        if (do_req(fd) != 0) { close(fd); return NULL; }
        a->lats[i] = now_ms() - t0;
    }
    close(fd);
    return NULL;
}
static int cmp_dbl(const void* a, const void* b) {
    double da = *(const double*)a, db = *(const double*)b;
    return (da > db) - (da < db);
}
int main(int argc, char** argv) {
    (void)argc;
    int port = atoi(argv[1]);
    int idle_n = atoi(argv[2]);
    int workers = atoi(argv[3]);
    int reqs = atoi(argv[4]);
    int* idles = (int*)malloc((size_t)(idle_n > 0 ? idle_n : 1) * sizeof(int));
    for (int i = 0; i < idle_n; i++) {
        idles[i] = connect_to(port);
        if (idles[i] < 0 || do_req(idles[i]) != 0) { fprintf(stderr, "idle %d failed\n", i); return 1; }
    }
    pthread_t* th = (pthread_t*)malloc((size_t)workers * sizeof(pthread_t));
    worker_arg* args = (worker_arg*)malloc((size_t)workers * sizeof(worker_arg));
    double* all_lats = (double*)malloc((size_t)(workers * reqs) * sizeof(double));
    double t0 = now_ms();
    for (int i = 0; i < workers; i++) {
        args[i].port = port; args[i].reqs = reqs; args[i].lats = all_lats + (size_t)i * (size_t)reqs;
        pthread_create(&th[i], NULL, worker_fn, &args[i]);
    }
    for (int i = 0; i < workers; i++) pthread_join(th[i], NULL);
    double elapsed_s = (now_ms() - t0) / 1000.0;
    qsort(all_lats, (size_t)(workers * reqs), sizeof(double), cmp_dbl);
    double p95 = all_lats[(size_t)((double)(workers * reqs) * 0.95)];
    printf("%.1f %.3f\n", (double)(workers * reqs) / elapsed_s, p95);
    for (int i = 0; i < idle_n; i++) close(idles[i]);
    free(idles); free(th); free(args); free(all_lats);
    return 0;
}
"""


def run_http_once(server_bin, load_bin, idle_n, workers=16, reqs=250):
    proc = subprocess.Popen([server_bin], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    line = proc.stdout.readline().strip()
    if not line.startswith("PORT="):
        proc.kill()
        raise RuntimeError(f"unexpected server output: {line!r}")
    port = int(line.split("=", 1)[1])
    try:
        r = subprocess.run(
            [load_bin, str(port), str(idle_n), str(workers), str(reqs)],
            capture_output=True, text=True, check=True,
        )
        rps, p95 = map(float, r.stdout.strip().split())
        return rps, p95
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()


def main():
    tmp = tempfile.mkdtemp(prefix="nc_async_bench_")
    try:
        await_nc = os.path.join(tmp, "bench_await.nc")
        await_bin = os.path.join(tmp, "bench_await_bin")
        http_nc = os.path.join(tmp, "bench_http.nc")
        http_bin = os.path.join(tmp, "bench_http_bin")
        load_c = os.path.join(tmp, "load.c")
        load_bin = os.path.join(tmp, "load_bin")

        with open(await_nc, "w") as f:
            f.write(AWAIT_SRC)
        with open(http_nc, "w") as f:
            f.write(HTTP_SRC)
        with open(load_c, "w") as f:
            f.write(LOAD_GEN_C)

        subprocess.run([CC_BIN, "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", load_c, "-o", load_bin, "-lpthread"], check=True)
        subprocess.run([NC_BIN, "build", "--release", await_nc, "-o", await_bin], check=True)

        # 1. Direct await 20k
        await_runs = []
        await_out = ""
        for _ in range(3):
            t0 = time.perf_counter()
            r = subprocess.run([await_bin], capture_output=True, text=True, check=True)
            await_runs.append(round((time.perf_counter() - t0) * 1000.0, 2))
            await_out = r.stdout.strip()
        assert await_out == "600110000", f"unexpected await output: {await_out}"

        # 2. Dev (-O0) vs Release (-O2) build latency on http_server app
        dev_builds, rel_builds = [], []
        for idx in range(3):
            cache_dir = os.path.join(tmp, f"cache_dev_{idx}")
            env = dict(os.environ, NC_CACHE_DIR=cache_dir)
            t0 = time.perf_counter()
            subprocess.run([NC_BIN, "build", http_nc, "-o", os.path.join(tmp, f"dev_{idx}")], env=env, check=True)
            dev_builds.append(round((time.perf_counter() - t0) * 1000.0, 1))

            cache_rel = os.path.join(tmp, f"cache_rel_{idx}")
            env_rel = dict(os.environ, NC_CACHE_DIR=cache_rel)
            t0 = time.perf_counter()
            subprocess.run([NC_BIN, "build", "--release", http_nc, "-o", http_bin], env=env_rel, check=True)
            rel_builds.append(round((time.perf_counter() - t0) * 1000.0, 1))

        # 3. HTTP server concurrency (500 and 2,000 idle keep-alive + 16 active workers)
        http_results = {}
        for idle_n in [500, 2000]:
            rps_runs, p95_runs = [], []
            for _ in range(3):
                rps, p95 = run_http_once(http_bin, load_bin, idle_n, workers=16, reqs=250)
                rps_runs.append(round(rps, 1))
                p95_runs.append(round(p95, 3))
            http_results[str(idle_n)] = {
                "idle_connections": idle_n,
                "active_workers": 16,
                "requests_per_run": 4000,
                "rps_runs": rps_runs,
                "median_rps": round(statistics.median(rps_runs), 1),
                "p95_ms_runs": p95_runs,
                "median_p95_ms": round(statistics.median(p95_runs), 3),
            }

        results = {
            "platform": f"{platform.system()} {platform.machine()}",
            "direct_await_20k": {
                "verified_output": await_out,
                "runs_ms": await_runs,
                "median_ms": round(statistics.median(await_runs), 2),
            },
            "http_server_build_ms": {
                "dev_o0_runs_ms": dev_builds,
                "dev_o0_median_ms": round(statistics.median(dev_builds), 1),
                "release_o2_runs_ms": rel_builds,
                "release_o2_median_ms": round(statistics.median(rel_builds), 1),
            },
            "http_server_epoll_concurrency": http_results,
        }
        with open("async_io_results.json", "w") as f:
            json.dump(results, f, indent=2)
            f.write("\n")
        print(json.dumps(results, indent=2))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
