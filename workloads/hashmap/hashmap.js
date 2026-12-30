const m = new Map();
for (let i = 0; i < 100000; i++) {
  const k = "k" + (i % 20000);
  const prev = m.get(k) || 0;
  m.set(k, prev + (i % 97) + 1);
}
let total = 0;
for (let r = 0; r < 5; r++) {
  for (let j = 0; j < 20000; j++) {
    total += m.get("k" + j) || 0;
  }
}
console.log(total);
