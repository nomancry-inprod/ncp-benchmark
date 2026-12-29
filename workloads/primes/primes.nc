mod bench_primes

fn is_prime(n: i64) -> bool {
    if n < 2 {
        return false
    }
    let mut d: i64 = 2
    while d * d <= n {
        if n % d == 0 {
            return false
        }
        d = d + 1
    }
    return true
}

pub fn main() uses [IO] {
    let mut count: i64 = 0
    let mut n: i64 = 2
    while n <= 200000 {
        if is_prime(n) {
            count = count + 1
        }
        n = n + 1
    }
    print(i64_to_str(count))
}
