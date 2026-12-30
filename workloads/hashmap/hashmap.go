package main

import (
	"fmt"
	"strconv"
)

func main() {
	m := make(map[string]int64)
	for i := int64(0); i < 100000; i++ {
		k := "k" + strconv.FormatInt(i%20000, 10)
		m[k] = m[k] + (i % 97) + 1
	}
	var total int64
	for r := 0; r < 5; r++ {
		for j := int64(0); j < 20000; j++ {
			k := "k" + strconv.FormatInt(j, 10)
			total += m[k]
		}
	}
	fmt.Println(total)
}
