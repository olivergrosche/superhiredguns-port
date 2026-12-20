"""All guns: number, description, colours, how it is held.  python -I tools/waffen_liste.py <version> <id> ...   renders them, four at a time, in the style of gun 25 (f4) or of the pistol 18"""
import sys, concurrent.futures as cf
sys.path.insert(0, 'tools')
import waffen_ki as K
M = "grey-brown metal, black, a few bright cream highlights"
W = {
1: ("a huge shoulder cannon, a thick smooth cylinder like a big drum, grey metal above and dark red to orange below, the front end is simply the wide open end of the cylinder, NO thin barrel and no nozzle sticks out of it, vertical cooling slots near the front, three rings at the rear, a bright rounded sight housing on top with a small green lens, and a black display with red digits on the side", M + ", dark red and orange underside, red digits, a little green", "schulter"),
2: ("a rocket launcher: a grey body with ribbed side vents, a bright red stripe, a black sight on top and a curved pistol grip; at the front sits the ROCKET: a big round ball shaped grey warhead, larger than a fist and thicker than the tube, behind it a yellow and black checked collar with four small fins, it is the most eye-catching part at the far end", M + ", red stripe, yellow and black checks", "schulter"),
3: ("a laser cannon: a thick long tube, dark grey and black above, rust red and orange below, with three glowing green rings around it, a flat bright rail sight on top and two short angled grips underneath", M + ", rust orange, glowing green rings", "schulter"),
4: ("a heavy machine gun with a bundle of several parallel long barrels held together by two clamps, a small box with four red lights on top, a thin bare steel bar as handle underneath and a spade handle at the rear; no part of the gun itself is magenta or purple", M + ", small red lights", "lafette"),
5: ("a hand laser pistol with a wide funnel shaped muzzle, a swelling smooth body and a ribbed light grey grip", M, "pistole"),
6: ("a particle beam rifle: a short stubby barrel with dark cooling rings, a rounded body with three small red lights, a claw shaped fore grip and a smooth light grey and ochre stock", M + ", a little ochre, small red lights", "gewehr"),
7: ("a big automatic gun: a long flat bright grey slide like barrel housing with two small red lights at the rear, black ribs underneath, a wide bright box magazine in the middle and a black and grey ribbed pistol grip, no stock", M + ", small red lights", "gewehr"),
8: ("a flamethrower: a claw shaped bright nozzle over a small orange pilot flame holder, a curved grey fuel pipe below the front, a black body with small red lights, a bright green gas bottle hanging underneath in the middle and a ribbed grey pistol grip", M + ", bright green bottle, orange, small red lights", "gewehr"),
9: ("a compact flamethrower: a round bright nozzle with a red tip, a thin ribbed hose along the underside, a ribbed grey body with a dark green ring, a bright green gas bottle sticking out at the rear, a small front handle and a black ribbed pistol grip", M + ", bright green bottle, dark green, red tip", "gewehr"),
10: ("a pistol with a thick orange and dark red ribbed silencer at the front, a bright grey slide, black details and a slim grey grip", M + ", orange and dark red silencer", "pistole"),
11: ("a small automatic pistol with a perforated black barrel jacket, an orange round emblem on the side, a short magazine in front of the trigger and a curved reddish brown wooden grip", M + ", orange and red brown wood", "pistole"),
12: ("a slim long machine gun: a long thin perforated barrel jacket, a small bright grey receiver and a thin wire stock at the rear, below the jacket a plain black fore grip; no part of the gun itself is magenta or purple", M, "gewehr"),
13: ("an automatic rifle with a bright grey barrel with two rings at the muzzle, a brown wooden fore grip, a straight grey box magazine standing upright ON TOP of the receiver, a small red light, a dark red and black checkered pistol grip and a black and grey checkered stock", M + ", warm brown, dark red", "gewehr"),
14: ("a sniper rifle: a long slim smooth dark barrel with a few bright highlights, a long dark telescopic sight on top and a dark angular stock", M + ", mostly dark", "gewehr"),
15: ("a heavy hunting rifle: a thin bright barrel, a dark red ribbed wooden handguard, a bright grey receiver, a small box magazine and a golden brown speckled wooden stock", M + ", dark red, golden brown wood", "gewehr"),
16: ("a big revolver, Smith and Wesson model 29: a bright steel barrel, a large six shot cylinder, a visible hammer and a light grey ribbed grip", M, "pistole"),
17: ("a double barrelled shotgun: two bright grey barrels side by side, an orange brown ribbed wooden fore end, a black receiver with a green inlay on top and a golden brown speckled wooden stock", M + ", orange brown wood, dark green", "gewehr"),
18: ("a heavy angular service pistol: a thick bright grey square slide, black lower frame with a rail and a slanted grey and black grip", M, "pistole"),
19: ("a blaster pistol: a long bright grey barrel with a black strip below, a dark block at the rear and a smooth dark red and orange brown grip", M + ", dark red and orange brown grip", "pistole"),
20: ("a short stubby large calibre handgun: a round ribbed dark muzzle, a bright round steel body, small sights and an orange brown speckled wooden grip", M + ", orange brown wood", "pistole"),
21: ("a sonic stun pistol: a thick round head with black cooling slots on top and an orange underside, a glowing red point in the middle of the muzzle, a bright grey body and a black and grey ribbed grip", M + ", orange, glowing red tip", "pistole"),
23: ("a real ripe BANANA, a piece of fruit and nothing else, there is NO gun, NO pistol grip and NO metal in this picture: golden yellow skin with a bright highlight and brown shading, the far end with the small black tip points forward into the depth like the muzzle of a pistol and curves slightly upwards", "golden yellow, cream highlight, brown, black tips", "banane"),
24: ("a strange stun device that is only an open ring, a horseshoe magnet of thick orange brown segments with bright steel pole caps and small metal prongs at both open ends, the open ends point forward into the depth; it has NO pistol grip and NO handle at all", M + ", orange brown", "ring"),
26: ("a short thick grenade launcher: a wide bright grey muzzle ring, a dark green cylindrical barrel with a bright highlight, an orange and yellow checkered pump grip underneath, a second green chamber and a black and dark red ribbed grip", M + ", dark green, orange and yellow checks, dark red", "gewehr"),
}
if __name__ == "__main__":
    v = sys.argv[1]
    def one(i):
        d, c, g = W[i]
        return K.render(i, v, d, c, g, "waffen/roh/18_a.jpg" if g in ("pistole", "banane", "ring") and i != 18 else "waffen/roh/25_f4.jpg", True, "24", "4:3")
    with cf.ThreadPoolExecutor(4) as x: list(x.map(one, map(int, sys.argv[2:])))
