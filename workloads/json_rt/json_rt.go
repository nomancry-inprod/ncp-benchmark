package main

import (
	"encoding/json"
	"fmt"
)

type Item struct {
	ID     int64  `json:"id"`
	Score  int64  `json:"score"`
	Active bool   `json:"active"`
	Tag    string `json:"tag"`
}

func main() {
	var total int64
	for i := int64(0); i < 20000; i++ {
		it := Item{
			ID:     i,
			Score:  (i * 37) % 10000,
			Active: (i % 2) == 0,
			Tag:    "item",
		}
		b, err := json.Marshal(it)
		if err != nil {
			panic(err)
		}
		var dec Item
		if err := json.Unmarshal(b, &dec); err != nil {
			panic(err)
		}
		a := int64(0)
		if dec.Active {
			a = 1
		}
		total += dec.ID + dec.Score + a + int64(len(dec.Tag))
	}
	fmt.Println(total)
}
