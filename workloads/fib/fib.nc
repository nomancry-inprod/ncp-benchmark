mod bench_fib

fn fib(n: i64) -> i64 {
    if n < 2 {
        return n
    }
    return fib(n - 1) + fib(n - 2)
}

pub fn main() uses [IO] {
    print(i64_to_str(fib(38)))
}
