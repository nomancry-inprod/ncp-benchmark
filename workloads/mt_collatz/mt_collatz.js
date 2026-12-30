const { Worker, isMainThread, parentPort, workerData } = require("worker_threads");

function collatzRange(start, endIncl) {
  let total = 0;
  for (let i = start; i <= endIncl; i++) {
    let n = i;
    let steps = 0;
    while (n > 1) {
      if (n % 2 === 0) n = n / 2;
      else n = 3 * n + 1;
      steps++;
    }
    total += steps;
  }
  return total;
}

if (!isMainThread) {
  parentPort.postMessage(collatzRange(workerData[0], workerData[1]));
} else {
  const ranges = [
    [1, 250000],
    [250001, 500000],
    [500001, 750000],
    [750001, 1000000],
  ];
  Promise.all(
    ranges.map(
      (r) =>
        new Promise((resolve, reject) => {
          const w = new Worker(__filename, { workerData: r });
          w.on("message", resolve);
          w.on("error", reject);
        })
    )
  ).then((vals) => {
    console.log(vals.reduce((a, b) => a + b, 0));
  });
}
