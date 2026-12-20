"""First-person gun pictures by Google's image model from the original side views.
python -I tools/waffen_ki.py <id> <variant name> "<description>" "<colours>" [griff=gewehr|vorn|pistole|schulter] [ref=<picture of the gun already drawn>]     key: user variable GEMINI_API_KEY, never printed
writes waffen/roh/<id>_<variant>.png   (about 3 US cents per picture)"""
import sys, os, json, base64, urllib.request, urllib.error, winreg
MODEL = "gemini-nano-banana-3"
def key():
    k = os.environ.get("GEMINI_API_KEY")
    if not k:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, "Environment") as h: k = winreg.QueryValueEx(h, "GEMINI_API_KEY")[0]
    return k.strip()
TEXT = """The attached image is the original 1993 Amiga pixel art of a weapon from a science fiction game, seen from the side: {desc}.
Redraw exactly THIS weapon as the weapon sprite of a classic 1990s first person shooter such as Doom.
{view}
{hands}
Keep the parts, proportions, materials and colours of the original: {colours}.
Light from the upper left, hard shading, strong contrast, few clearly separated colour areas, crisp edges, so that it can be reduced to 90 pixels width with a 32 colour palette.
Background: one completely flat pure green (#00FF00), no gradient, no shadow on the background, no muzzle flash, no text, no frame, no other objects."""
GLOVE = " Gloves and sleeves: thick closed armoured gloves with cuffs and armoured sleeves; no skin, no fingertips. IMPORTANT: draw gloves and sleeves completely in shades of pure MAGENTA (from very dark magenta to bright #FF40FF), as a marker colour that is replaced later; nothing else in the picture is magenta or pink."
GRIP = {    # how somebody really holds it: never mirrored
"gewehr": "Two hands hold it the way a soldier really holds a rifle, clearly ASYMMETRIC, never mirrored: the RIGHT hand is at the back, close to the viewer, wrapped around the pistol grip under the receiver; only the back of this glove peeks out at the lower right beside the weapon and its wrist leaves the picture at the lower edge right of the centre. The LEFT hand is much further forward and therefore clearly smaller: it supports the handguard from below, the palm is hidden under the gun, the thumb lies along the left side and the fingertips curl up on the right side of the handguard; the left forearm comes in diagonally from the lower left corner. The two arms have different positions, different sizes and different angles." + GLOVE,
"vorn": "Only ONE hand is visible, as on the shotgun of Doom: the LEFT hand far forward supports the handguard from below, the palm hidden under the gun, the thumb along the left side, the fingertips curling up on the right side; its forearm comes in diagonally from the lower left corner and passes under the weapon. The right hand is hidden behind the stock and must not be drawn." + GLOVE,
"pistole": "The RIGHT hand holds the grip from below in the centre, its forearm leaves the picture at the lower edge a little right of the centre. The LEFT hand supports it from the lower left, lies lower and partly covered by the right hand, its forearm comes in diagonally from the lower left. Clearly asymmetric, never mirrored." + GLOVE,
"schulter": "The heavy weapon rests on the right shoulder: the RIGHT hand holds the rear grip under the tube at the lower right, mostly hidden, the LEFT hand holds the front grip further forward on the left side and is smaller, its forearm comes in diagonally from the lower left corner. Clearly asymmetric, never mirrored." + GLOVE}
VIEW = {
"mitte": """View: first person like the chaingun or shotgun sprite in Doom: the weapon is held at chest height in the exact centre, the viewer looks along it from behind at a LOW angle of only about 20 degrees above the barrel. Extreme foreshortening: the rear end of the receiver with the rear sight is large and close, the long barrel behind it shrinks to a short stub. NOT a top-down view. The whole visible weapon is about as wide as it is high, compact and massive. The back of the weapon runs out of the picture at the lower edge, the muzzle is at the top centre. Nearly symmetrical left and right, no rotation, no tilt.""",
"rechts": """View: first person like the rifle in Counter-Strike or Half-Life. The weapon is held low at the lower right and aims FORWARD, AWAY from the viewer, INTO THE DEPTH of the picture at a target far ahead in the centre of the screen. It does NOT point to the left, this is not a side view: we look along the weapon from behind, from slightly above and slightly from its left. Because of that it is strongly foreshortened: barrel and handguard together look short and shrink quickly with distance, the muzzle is tiny, the rear of the receiver with the rear sight is big, the stock is seen almost end-on, very big and cut off by the lower right corner of the picture.
The angle on the picture: the top edge of the weapon rises only gently from the lower right to the upper left, about {slope} degrees above the horizontal. The eye is only a little higher than the weapon, so the weapon looks low and flat. The upper half of the picture stays completely empty green.
The stock and both forearms leave the picture only through the LOWER or the RIGHT edge; nothing touches the left or the upper edge."""}
GRIPR = {
"gewehr": "Two hands hold it the way a soldier really holds a rifle: the RIGHT hand at the pistol grip close to the viewer, large, seen from behind with the back of the hand and the thumb, index finger at the trigger, the right forearm leaves the picture at the lower right corner. The LEFT hand further forward and smaller, supports the handguard from below, the fingers wrap around the near left side, the left forearm comes in from the lower edge left of the centre.",
"pistole": "Only the RIGHT hand: it holds the grip, seen from behind and the left with thumb and fingers closed around the grip, the index finger at the trigger; the right forearm comes in from the lower right corner. No left hand. The pistol is drawn big, so that pistol, hand and forearm together are as large as the rifle with its arms on the second image.",
"banane": "Only the RIGHT hand: its closed fist wraps directly around the rear third of the banana itself, the yellow skin is visible between thumb and fingers and the stalk comes out at the back of the fist; the index finger is stretched out along the banana as if on a trigger; the right forearm comes in from the lower right corner. No left hand. Drawn big, as large as the pistol on the second image.",
"ring": "Only the RIGHT hand: its closed fist wraps directly around the closed rear side of the ring itself like around the handle of a kettlebell, the orange brown segment is visible between the fingers, the open ends point forward into the depth; the right forearm comes in from the lower right corner. No left hand. Drawn big, as large as the pistol on the second image.",
"lafette": "Two hands carry the heavy gun at hip height: the RIGHT hand at the spade handle at the rear, large, its forearm leaves the picture at the lower right corner; the LEFT hand further forward and smaller, holds the thin handle underneath the barrels, its forearm comes in from the lower edge left of the centre.",
"schulter": "The heavy weapon is held with both hands: the RIGHT hand at the rear grip, large, its forearm leaves the picture at the lower right corner; the LEFT hand further forward and smaller, supports it from below, its forearm comes in from the lower edge left of the centre."}
REFHAND = "The second image shows this weapon already drawn correctly from the first person view. Keep the weapon exactly like that: same view, same shape, same size, same place, same pixel style. Change only the hands and arms so that they match the description above."
REFFLAT = "The second image shows ANOTHER weapon of the same game, already drawn the right way. Use exactly the same drawing style, pixel size, line width, light, camera angle, size on the picture, place at the lower right edge, and the same gloves and sleeves. But the weapon in the hands must be the one from the FIRST image, not the one from the second."
def render(i, variant, desc, colours, grip, ref, side, slope="15", shape="1:1"):
    h = GRIPR[grip] + GLOVE if side and grip else GRIP.get(grip, "Only the weapon itself, no hands, no arms, no person.")
    img = base64.b64encode(open(f"waffen/vorlage/{i:02d}.png", "rb").read()).decode()
    parts = [{"text": TEXT.format(desc=desc, colours=colours, hands=h, view=VIEW["rechts"].replace("{slope}", slope) if side else VIEW["mitte"])}, {"inline_data": {"mime_type": "image/png", "data": img}}]
    if ref: parts += [{"text": "" + (REFFLAT if side else REFHAND) + ""}, {"inline_data": {"mime_type": "image/jpeg", "data": base64.b64encode(open(ref, "rb").read()).decode()}}]
    body = {"contents": [{"parts": parts}],
            "generationConfig": {"responseModalities": ["IMAGE"], "imageConfig": {"aspectRatio": shape, "imageSize": "1K"}}}
    q = urllib.request.Request(f"https://generativelanguage.googleapis.com/v1beta/models/{MODEL}:generateContent", json.dumps(body).encode(), {"Content-Type": "application/json", "x-goog-api-key": key()})
    try: r = json.load(urllib.request.urlopen(q, timeout=180))
    except urllib.error.HTTPError as e: print("Fehler", e.code, e.read().decode(errors="replace")[:600]); return False
    for c in r.get("candidates", []):
        for p in c.get("content", {}).get("parts", []):
            b = p.get("inlineData") or p.get("inline_data")
            if b:
                ext = "png" if "png" in b.get("mimeType", b.get("mime_type", "")) else "jpg"
                f = f"waffen/roh/{i:02d}_{variant}.{ext}"; open(f, "wb").write(base64.b64decode(b["data"])); print(f, r.get("usageMetadata", {}).get("totalTokenCount")); return True
    print("kein Bild:", json.dumps(r)[:500]); return False
def change(src, dst, text, shape="4:3"):
    """changes a finished picture as described; everything else stays"""
    body = {"contents": [{"parts": [{"text": "Edit this picture. Keep drawing style, pixel size, colours, the flat green background, position and size. " + text}, {"inline_data": {"mime_type": "image/jpeg", "data": base64.b64encode(open(src, "rb").read()).decode()}}]}],
            "generationConfig": {"responseModalities": ["IMAGE"], "imageConfig": {"aspectRatio": shape, "imageSize": "1K"}}}
    q = urllib.request.Request(f"https://generativelanguage.googleapis.com/v1beta/models/{MODEL}:generateContent", json.dumps(body).encode(), {"Content-Type": "application/json", "x-goog-api-key": key()})
    try: r = json.load(urllib.request.urlopen(q, timeout=180))
    except urllib.error.HTTPError as e: print("Fehler", e.code, e.read().decode(errors="replace")[:600]); return False
    for c in r.get("candidates", []):
        for p in c.get("content", {}).get("parts", []):
            if "inlineData" in p: open(dst, "wb").write(base64.b64decode(p["inlineData"]["data"])); print(dst); return True
    print("kein Bild:", json.dumps(r)[:500]); return False
if __name__ == "__main__":
    a = sys.argv
    o = dict(x.split("=", 1) for x in a[5:]); sys.exit(0 if render(int(a[1]), a[2], a[3], a[4], o.get("griff"), o.get("ref"), "seite" in o, o.get("winkel", "15"), o.get("format", "1:1")) else 1)
