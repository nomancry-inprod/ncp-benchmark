mod json_rt

#[derive(Json)]
struct Item {
    id: i64,
    score: i64,
    active: bool,
    tag: str,
}

pub fn main() uses [IO] {
    let mut total: i64 = 0
    let mut i: i64 = 0
    while i < 20000 {
        let it = Item {
            id: i,
            score: (i * 37) % 10000,
            active: (i % 2) == 0,
            tag: "item",
        }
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
    print_i64(total)
}
