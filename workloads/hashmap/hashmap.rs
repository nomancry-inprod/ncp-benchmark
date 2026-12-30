use std::collections::HashMap;

fn main() {
    let mut m: HashMap<String, i64> = HashMap::new();
    for i in 0i64..100_000 {
        let k = format!("k{}", i % 20_000);
        let prev = *m.get(&k).unwrap_or(&0);
        m.insert(k, prev + (i % 97) + 1);
    }
    let mut total: i64 = 0;
    for _ in 0..5 {
        for j in 0i64..20_000 {
            let k = format!("k{}", j);
            total += *m.get(&k).unwrap_or(&0);
        }
    }
    println!("{}", total);
}
