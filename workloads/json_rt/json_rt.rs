struct Item {
    id: i64,
    score: i64,
    active: bool,
    tag: String,
}

fn to_json(it: &Item) -> String {
    format!(
        "{{\"id\":{},\"score\":{},\"active\":{},\"tag\":\"{}\"}}",
        it.id, it.score, it.active, it.tag
    )
}

fn from_json(s: &str) -> Option<Item> {
    let id_start = s.find("\"id\":")? + 5;
    let id_end = s[id_start..].find(',')? + id_start;
    let id: i64 = s[id_start..id_end].parse().ok()?;

    let sc_start = s.find("\"score\":")? + 8;
    let sc_end = s[sc_start..].find(',')? + sc_start;
    let score: i64 = s[sc_start..sc_end].parse().ok()?;

    let ac_start = s.find("\"active\":")? + 9;
    let active = s[ac_start..].starts_with("true");

    let tg_start = s.find("\"tag\":\"")? + 7;
    let tg_end = s[tg_start..].find('"')? + tg_start;
    let tag = s[tg_start..tg_end].to_string();

    Some(Item { id, score, active, tag })
}

fn main() {
    let mut total: i64 = 0;
    for i in 0i64..20_000 {
        let it = Item {
            id: i,
            score: (i * 37) % 10_000,
            active: (i % 2) == 0,
            tag: "item".to_string(),
        };
        let encoded = to_json(&it);
        if let Some(dec) = from_json(&encoded) {
            total += dec.id + dec.score + if dec.active { 1 } else { 0 } + dec.tag.len() as i64;
        }
    }
    println!("{}", total);
}
