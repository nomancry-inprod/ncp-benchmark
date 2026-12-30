package main

import (
	"fmt"
	"strings"
)

func main() {
	var b strings.Builder
	for i := 0; i < 20000; i++ {
		b.WriteString("abgdefgh")
	}
	s := b.String()
	needles := [4]string{"ghz", "ghx", "ghy", "ghw"}
	hits := 0
	for j := 0; j < 10000; j++ {
		if strings.Contains(s, needles[j&3]) {
			hits++
		}
	}
	fmt.Println(len(s) + hits)
}
