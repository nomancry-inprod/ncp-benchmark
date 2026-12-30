use std::thread;

fn collatz_range(start: i64, end_incl: i64) -> i64 {
    let mut total: i64 = 0;
    for i in start..=end_incl {
        let mut n = i;
        let mut steps: i64 = 0;
        while n > 1 {
            if n % 2 == 0 {
                n /= 2;
            } else {
                n = 3 * n + 1;
            }
            steps += 1;
        }
        total += steps;
    }
    total
}

fn main() {
    let handles = [
        thread::spawn(|| collatz_range(1, 250_000)),
        thread::spawn(|| collatz_range(250_001, 500_000)),
        thread::spawn(|| collatz_range(500_001, 750_000)),
        thread::spawn(|| collatz_range(750_001, 1_000_000)),
    ];
    let mut sum: i64 = 0;
    for h in handles {
        sum += h.join().unwrap();
    }
    println!("{}", sum);
}
