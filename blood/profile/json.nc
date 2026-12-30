mod profile_json

#[derive(Json)]
struct Item {
    id: i64,
    score: i64,
    active: bool,
    tag: str,
}

fn value(raw: str) -> i64 {
    match Item_from_json(raw) {
        Ok(dec) => {
            let a = if dec.active { 1 } else { 0 }
            return dec.id + dec.score + a + str_len(dec.tag)
        }
        Err(_) => { return -1 }
    }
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
    let mut direct: i64 = 0
    i = 0
    let t6 = mono_now_ns()
    while i < 20000 {
        direct = direct + value(docs[i])
        i = i + 1
    }
    let t7 = mono_now_ns()
    let d0 = docs.get(999).unwrap_or("")
    let d1 = docs.get(4566).unwrap_or("")
    let d2 = docs.get(12051).unwrap_or("")
    let d3 = docs.get(18704).unwrap_or("")
    let mut hot: i64 = 0
    i = 0
    let t8 = mono_now_ns()
    while i < 5000 {
        hot = hot + value(d0) + value(d1) + value(d2) + value(d3)
        i = i + 1
    }
    let t9 = mono_now_ns()
    print_i64(t1 - t0)
    print_i64(t3 - t2)
    print_i64(t5 - t4)
    print_i64(t7 - t6)
    print_i64(t9 - t8)
    print_i64(direct)
    print_i64(hot)
    print_i64(total)
    print_i64(size)
    print_i64(check)
}
