mod mt_collatz

fn collatz_range(start: i64, end_incl: i64) -> i64 {
    let mut total: i64 = 0
    let mut i: i64 = start
    while i <= end_incl {
        let mut n = i
        let mut steps: i64 = 0
        while n > 1 {
            if n % 2 == 0 {
                n = n / 2
            } else {
                n = 3 * n + 1
            }
            steps = steps + 1
        }
        total = total + steps
        i = i + 1
    }
    return total
}

pub fn main() uses [IO] {
    let t1 = spawn collatz_range(1, 250000)
    let t2 = spawn collatz_range(250001, 500000)
    let t3 = spawn collatz_range(500001, 750000)
    let t4 = spawn collatz_range(750001, 1000000)
    let sum = (await t1) + (await t2) + (await t3) + (await t4)
    print_i64(sum)
}
