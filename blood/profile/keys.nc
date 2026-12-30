mod profile_keys

pub fn main() uses [IO, Clock] {
    let mut keys = vec[str]()
    let mut j: i64 = 0
    while j < 20000 {
        keys.push(str_concat("k", i64_to_str(j)))
        j = j + 1
    }
    let mut i: i64 = 0
    let mut size: i64 = 0
    let t0 = mono_now_ns()
    while i < 200000 {
        let k = str_concat("k", i64_to_str(i % 20000))
        size = size + str_len(k)
        i = i + 1
    }
    let t1 = mono_now_ns()
    let mut m = map[str, i64]()
    i = 0
    let t2 = mono_now_ns()
    while i < 100000 {
        let k = keys.get(i % 20000).unwrap_or("")
        let prev = match m.get(k) { Some(v) => v, None => 0 }
        m.set(k, prev + (i % 97) + 1)
        i = i + 1
    }
    let t3 = mono_now_ns()
    let mut total: i64 = 0
    let mut r: i64 = 0
    while r < 5 {
        j = 0
        while j < 20000 {
            let k = keys.get(j).unwrap_or("")
            let v = match m.get(k) { Some(x) => x, None => 0 }
            total = total + v
            j = j + 1
        }
        r = r + 1
    }
    let t4 = mono_now_ns()
    let mut direct: i64 = 0
    r = 0
    let ta = mono_now_ns()
    while r < 5 {
        j = 0
        while j < 20000 {
            let x = match m.get(keys[j]) { Some(v) => v, None => 0 }
            direct = direct + x
            j = j + 1
        }
        r = r + 1
    }
    let tb = mono_now_ns()
    i = 0
    while i < 100000 {
        let k = keys.get(i % 20000).unwrap_or("")
        m.set(k, i)
        i = i + 1
    }
    let t5 = mono_now_ns()
    let mut sum: i64 = 0
    j = 0
    while j < 20000 {
        sum = sum + m.get(keys.get(j).unwrap_or("")).unwrap_or(0)
        j = j + 1
    }
    print_i64(t1 - t0)
    print_i64(t3 - t2)
    print_i64(t4 - t3)
    print_i64(t5 - tb)
    print_i64(tb - ta)
    print_i64(direct)
    print_i64(size)
    print_i64(total)
    print_i64(sum)
}
