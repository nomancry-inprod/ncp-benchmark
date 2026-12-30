import json

total = 0
for i in range(20000):
    it = {
        "id": i,
        "score": (i * 37) % 10000,
        "active": (i % 2) == 0,
        "tag": "item",
    }
    dec = json.loads(json.dumps(it))
    total += dec["id"] + dec["score"] + (1 if dec["active"] else 0) + len(dec["tag"])
print(total)
