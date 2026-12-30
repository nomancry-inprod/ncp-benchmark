package main

import (
	"fmt"
	"sync"
)

func collatzRange(start, endIncl int64) int64 {
	var total int64
	for i := start; i <= endIncl; i++ {
		n := i
		var steps int64
		for n > 1 {
			if n%2 == 0 {
				n /= 2
			} else {
				n = 3*n + 1
			}
			steps++
		}
		total += steps
	}
	return total
}

func main() {
	ranges := [4][2]int64{
		{1, 250000},
		{250001, 500000},
		{500001, 750000},
		{750001, 1000000},
	}
	var results [4]int64
	var wg sync.WaitGroup
	wg.Add(4)
	for idx := 0; idx < 4; idx++ {
		go func(k int) {
			defer wg.Done()
			results[k] = collatzRange(ranges[k][0], ranges[k][1])
		}(idx)
	}
	wg.Wait()
	fmt.Println(results[0] + results[1] + results[2] + results[3])
}
