fn main() {
    let mut s = String::new();
    for _ in 0..20000 {
        s.push_str("abcdefgh");
    }
    let needles = ["zgh", "xgh", "ygh", "wgh"];
    let mut hits = 0;
    for j in 0..10000 {
        if s.contains(needles[j & 3]) {
            hits += 1;
        }
    }
    println!("{}", s.len() + hits);
}
