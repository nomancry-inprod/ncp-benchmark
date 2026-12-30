mod str_search_dense

pub fn main() -> i64
    uses [IO]
{
    let mut s = ""
    let mut i = 0
    while i < 20000 {
        s = str_concat(s, "abgdefgh")
        i = i + 1
    }
    let mut hits = 0
    let mut j = 0
    while j < 10000 {
        let mut needle = "ghz"
        let m = j % 4
        if m == 1 {
            needle = "ghx"
        } else if m == 2 {
            needle = "ghy"
        } else if m == 3 {
            needle = "ghw"
        }
        if str_contains(s, needle) {
            hits = hits + 1
        }
        j = j + 1
    }
    print(i64_to_str(str_len(s) + hits))
    return 0
}
