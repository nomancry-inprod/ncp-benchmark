mod str_search_absent

pub fn main() -> i64
    uses [IO]
{
    let mut s = ""
    let mut i = 0
    while i < 20000 {
        s = str_concat(s, "abcdefgh")
        i = i + 1
    }
    let mut hits = 0
    let mut j = 0
    while j < 10000 {
        let mut needle = "zgh"
        let m = j % 4
        if m == 1 {
            needle = "xgh"
        } else if m == 2 {
            needle = "ygh"
        } else if m == 3 {
            needle = "wgh"
        }
        if str_contains(s, needle) {
            hits = hits + 1
        }
        j = j + 1
    }
    print(i64_to_str(str_len(s) + hits))
    return 0
}
