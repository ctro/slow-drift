# The unfolding, one row a kind. Run in build/shots after tests/unfold.txt.
from PIL import Image
s = Image.new("RGB", (7 * 190, 4 * 190), "#222")
for i in range(28):
    s.paste(Image.open(f"u{i}.png").convert("RGB").resize((184, 184)), (i % 7 * 190 + 3, i // 7 * 190 + 3))
s.save("strip.png")
