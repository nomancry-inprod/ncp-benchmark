m = {}
for i in range(100000):
    k = f"k{i % 20000}"
    m[k] = m.get(k, 0) + (i % 97) + 1
total = 0
for _ in range(5):
    for j in range(20000):
        total += m.get(f"k{j}", 0)
print(total)
