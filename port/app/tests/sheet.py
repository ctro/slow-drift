# One contact sheet of the 42 kinds from the simulator's screenshots. Run in build/shots with fm1-base's Python, after tests/screens.txt.
from PIL import Image
s = Image.new("RGB", (7 * 190, 6 * 190), "#222")
for i in range(42):
    s.paste(Image.open(f"kind{i}.png").convert("RGB").resize((184, 184)), (i % 7 * 190 + 3, i // 7 * 190 + 3))
s.save("sheet.png")
