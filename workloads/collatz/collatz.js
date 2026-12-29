function collatzSteps(start) {
  let n = start;
  let steps = 0;
  while (n > 1) {
    if (n % 2 === 0) {
      n = n / 2;
    } else {
      n = 3 * n + 1;
    }
    steps++;
  }
  return steps;
}

let total = 0;
for (let i = 1; i <= 200000; i++) {
  total += collatzSteps(i);
}
console.log(total);
