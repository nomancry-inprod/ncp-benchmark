import threading

def collatz_range(start, end_incl, out, idx):
    total = 0
    for i in range(start, end_incl + 1):
        n = i
        steps = 0
        while n > 1:
            if (n & 1) == 0:
                n >>= 1
            else:
                n = 3 * n + 1
            steps += 1
        total += steps
    out[idx] = total

ranges = [(1, 250000), (250001, 500000), (500001, 750000), (750001, 1000000)]
results = [0, 0, 0, 0]
threads = [
    threading.Thread(target=collatz_range, args=(s, e, results, idx))
    for idx, (s, e) in enumerate(ranges)
]
for t in threads:
    t.start()
for t in threads:
    t.join()
print(sum(results))
