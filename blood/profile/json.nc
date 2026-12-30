mod profile_json

#[derive(Json)]
struct Item {
    id: i64,
    score: i64,
    active: bool,
    tag: str,
}

pub fn main() uses [IO, Clock] {
    let mut total: i64 = 0
    let mut i: i64 = 0
    let t0 = mono_now_ns()
    while i < 20000 {
        let it = Item { id: i, score: (i * 37) % 10000, active: (i % 2) == 0, tag: "item" }
        let encoded = Item_to_json(it)
        match Item_from_json(encoded) {
            Ok(dec) => {
                let a = if dec.active { 1 } else { 0 }
                total = total + dec.id + dec.score + a + str_len(dec.tag)
            }
            Err(_) => {}
        }
        i = i + 1
    }
    let t1 = mono_now_ns()
    let mut size: i64 = 0
    i = 0
    let t2 = mono_now_ns()
    while i < 20000 {
        let it = Item { id: i, score: (i * 37) % 10000, active: (i % 2) == 0, tag: "item" }
        let encoded = Item_to_json(it)
        size = size + str_len(encoded)
        i = i + 1
    }
    let t3 = mono_now_ns()
    let mut docs = vec[str]()
    i = 0
    while i < 20000 {
        let it = Item { id: i, score: (i * 37) % 10000, active: (i % 2) == 0, tag: "item" }
        docs.push(Item_to_json(it))
        i = i + 1
    }
    i = 0
    let mut check: i64 = 0
    let t4 = mono_now_ns()
    while i < 20000 {
        let encoded = docs.get(i).unwrap_or("")
        match Item_from_json(encoded) {
            Ok(dec) => {
                let a = if dec.active { 1 } else { 0 }
                check = check + dec.id + dec.score + a + str_len(dec.tag)
            }
            Err(_) => {}
        }
        i = i + 1
    }
    let t5 = mono_now_ns()
    print_i64(t1 - t0)
    print_i64(t3 - t2)
    print_i64(t5 - t4)
    print_i64(total)
    print_i64(size)
    print_i64(check)
}
