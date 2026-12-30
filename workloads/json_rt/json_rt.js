let total = 0;
for (let i = 0; i < 20000; i++) {
  const it = {
    id: i,
    score: (i * 37) % 10000,
    active: (i % 2) === 0,
    tag: "item",
  };
  const dec = JSON.parse(JSON.stringify(it));
  total += dec.id + dec.score + (dec.active ? 1 : 0) + dec.tag.length;
}
console.log(total);
