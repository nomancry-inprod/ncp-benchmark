mod bench_collatz

fn collatz_steps(start: i64) -> i64 {
    let mut n: i64 = start
    let mut steps: i64 = 0
    while n > 1 {
        if n % 2 == 0 {
            n = n / 2
        } else {
            n = 3 * n + 1
        }
        steps = steps + 1
    }
    return steps
}

pub fn main() uses [IO] {
    let mut total: i64 = 0
    let mut i: i64 = 1
    while i <= 200000 {
        total = total + collatz_steps(i)
        i = i + 1
    }
    print(i64_to_str(total))
}
