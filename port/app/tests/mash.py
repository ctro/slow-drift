# 900 random button, knob and key moves for the simulator, the same every time for one seed. python3 tests/mash.py [seed] > mash.txt
import random, sys
random.seed(int(sys.argv[1]) if len(sys.argv) > 1 else 4); down = set(); print("wait 1500")
B = "FX SEL HOME SAVE ARP PLAY OCT- OCT+ ENV LFO REC SEQ".split()
for i in range(900):
    x = random.random()
    if x < .35: print("tap", random.choice(B))
    elif x < .7: print("turn", random.choice("K1 K2 K3 K4 SELECT PRESET ALGO".split()), random.randint(-30, 30))
    elif x < .95:
        k = random.randrange(27)
        if k in down: down.discard(k); print("key", k, "up")
        else: down.add(k); print("key", k, "down")
    else: print("press SAVE\nwait 1400\nrelease SAVE")
    print("wait", random.choice([20, 60, 150, 500]))
print("wait 3000\nshot mash.png\nexpect bells >0")
