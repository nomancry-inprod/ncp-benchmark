mod hashmap

pub fn main() uses [IO] {
    let mut m = map[str, i64]()
    let mut i: i64 = 0
    while i < 100000 {
        let k = str_concat("k", i64_to_str(i % 20000))
        let prev = match m.get(k) { Some(v) => v, None => 0 }
        m.set(k, prev + (i % 97) + 1)
        i = i + 1
    }
    let mut total: i64 = 0
    let mut r: i64 = 0
    while r < 5 {
        let mut j: i64 = 0
        while j < 20000 {
            let k = str_concat("k", i64_to_str(j))
            let v = match m.get(k) { Some(x) => x, None => 0 }
            total = total + v
            j = j + 1
        }
        r = r + 1
    }
    print_i64(total)
}
