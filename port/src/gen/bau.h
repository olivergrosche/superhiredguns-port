/* The building kit of the map builder: everything a place (gen/<place>.c) needs to draw itself, furnish itself and hang its locks.
 * gen.c includes bau.c and then every gen/<place>.c it finds; a place is one function  static bool <place>_build(void).
 * No float, no malloc, no clock. Dice only through b_rn() and its friends, and never two of them (or one inside another call) in one
 * argument list: C does not say which is rolled first, and then two machines build two maps from one code.
 *
 * THE WORLD   23 x 23 cells, 20 levels. x grows to the east, y to the south; directions d: 0 north, 1 east, 2 south, 3 west.
 *             Levels below GROUND (11) begin as solid rock, from GROUND up there is air. One stands ON the block below or on a plate.
 * THE ORDER   settings (want.size ...) -> beats of the mission (b_beat) -> rooms, stairs, water -> locks and their solutions -> start and
 *             exit -> tasks of the rooms (b_use). The kit then does by itself: eggs, monsters and supplies by the sliders (within the
 *             figures of docs/kartenorte.md), barriers for monsters at every entrance of a room with eggs, sky, rim, automap, turning
 *             and mirroring of the whole map, and it checks everything. A map that fails is thrown away and built with other dice.
 * THE FIGURES The first six attempts also have to keep to the figures of docs/kartenorte.md: cells, levels, one-wide ways 30-45 %, straight
 *             ones 3-5 long, a great hall, loops, symmetry, four pillars in rows, crates, water by its slider, finds in the dead ends, eggs in groups, and to have
 *             room for as many eggs and containers as the sliders ask for: counted exactly as port/tests/gentest.c does. If none of them does, the one that missed them least is taken, at last the place
 *             is built with want.safe set: then it has to choose the plainest of everything, without b_rn. So a place needs no check of its
 *             own whether it has become too small; it only should not need more than two attempts on average (50 ms for all of them).
 *             GENWHY=1 in the environment prints the reason of every failure, "Mass: Wege 48 (30-45)" are the figures.
 *             A place with a check of its own in the first six attempts (if (s_gate && ...)) sets s_misfit before FAIL: 1 = almost, about 100 = clearly off, so the least bad attempt can be found again.
 *             GENDUMP writes the first failed attempt as a map for tools/kartenplan.py; GENWHY=2 also shows the way round a lock that nobody needs.
 *
 * A SMALL PLACE FROM START TO EXIT
 *     static bool hut_build(void)
 *     {
 *         b_sym(SYM_X);                                       // everything now also on the other side of the axis x = 11
 *         b_beat("Ankunft", 0, 1);                            // no eggs, a few things
 *         int yard = b_room(3, 12, 19, 20, GROUND, 1, R_SKY); // open ground without a roof
 *         b_beat("Haus", 2, 1);
 *         int hall = b_room(7, 4, 15, 9, GROUND, 2, R_WALLS | R_PLATE);
 *         b_pillars(8, 5, 14, 8, GROUND, 2, 3, P_STONE);
 *         b_sym(SYM_NONE);
 *         b_door(11, 10, GROUND, 0);
 *         int gate = b_lock(LK_KEY, 11, 3, GROUND, 0);         // a door that wants a key; one walks through it to the north
 *         b_exit(11, 2, GROUND, 2);                           // the exit, entered from the south, with EXIT beside it
 *         b_beat("Keller", 3, 2);
 *         int cellar = b_room(4, 4, 9, 9, 8, 1, R_PLATE);
 *         b_lift(16, 6, 8, GROUND, 3, 3);                     // call buttons above and below come along
 *         b_way(9, 6, 15, 6, 8, R_PLATE);
 *         b_key(gate, 4, 6, 8);
 *         b_use(yard, T_REST); b_use(hall, T_HALL); b_use(cellar, T_GUARD);
 *         b_start(10, 17, 12, 19, GROUND, 0);
 *         return b_ok();                                      // false when a call above asked for something impossible
 *     } */
#ifndef HG_BAU_H
#define HG_BAU_H
/* hg.h, gen.h and the C library: gen.c has them already */

enum { GROUND = 11 };
#define FAIL(why) do { g_genwhy = (why); return false; } while (0)      /* give this attempt up: FAIL("Turm passt nicht") */

/* ================================================================ settings and dice */
typedef struct { int env, size, levels, place, water, monsters, puzzles, gear; bool safe; } Want;
static Want want;                       /* the sliders, 0..2 each (env 0..4). want.safe: last resort, choose the plainest form and roll nothing */
static int  b_rn(int n);                /* 0 .. n-1.  int side = b_rn(2); */
static int  b_span(int a, int b);       /* a .. b, both ends included.  int len = b_span(3, 5); */
static bool b_pct(int p);               /* true in p of 100 cases.  bool pond = b_pct(60); */
static void b_mix(int *v, int n);       /* shuffles a list.  int wing[4] = {0,1,2,3}; b_mix(wing, 4); */
static int  b_by(int a, int b, int c, int v);      /* a, b or c for v = 0, 1, 2.  int n = b_by(2, 3, 4, want.size); */

/* ================================================================ sites and symmetry: draw in coordinates of your own */
/* From here on (0,0)..(w-1,h-1) is a rectangle whose north west corner lies at x, y of the site before, turned clockwise by 90 degrees
 * `turn` times (a turned site covers h x w cells) and, if wanted, mirrored left to right first. Sites can be nested.
 *     for (int k = 0; k < 4; k++) { b_site(X[k], Y[k], 9, 6, k, false); chapel(z); b_end(); }     // four chapels round a hall */
static void b_site(int x, int y, int w, int h, int turn, bool mirror);
static void b_end(void);                /* back to the site before */
/* What is drawn appears also at the mirrored places of this site: SYM_X left and right (axis x = (w-1)/2), SYM_Y top and bottom, SYM_XY both,
 * SYM_180 turned by half, SYM_4 turned by quarters (square sites). The site of the whole map is 23 x 23: axis 11.  b_sym(SYM_X); ... b_sym(SYM_NONE);
 * The symmetry of a site goes on holding for the sites laid inside it.
 * Locks and what opens them, start and exit exist once: they appear only where they are drawn, whatever the symmetry. Everything else appears at every place. */
enum { SYM_NONE, SYM_X, SYM_Y, SYM_180, SYM_XY, SYM_4 };
static void b_sym(int sym);
static int  b_abs(int x, int y, int z); /* the cell of the map (z*529+y*23+x, before the final turn) of a point of this site, -1 outside */

/* ================================================================ asking what is there (first image only) */
static bool b_open(int x, int y, int z);        /* room for a body: no wall, no block.  while (b_open(x, y - 1, z)) y--; */
static bool b_solid(int x, int y, int z);       /* wall or rock */
static bool b_stand(int x, int y, int z);       /* open, and something carries */
static int  b_cells(void);                      /* cells one can stand on so far, connected or not: add a wing while it is below the figure for the size */
static int  b_narrow(void);                     /* how many of them in a hundred lie in ways one cell wide: 30 to 45 is right. Below that dig corridors, above it rooms */
static int  b_hall(void);                       /* cells of the largest open space so far (what is one cell wide, a door, a gap between two walls ends it): 45 at size 0, 80 at the others has to be reached somewhere */
static int  b_levels(void);                     /* levels used so far: 3-4, 5-6, 7-10. The basin of a pool or lake counts as a level, a gallery too, a flight of stairs does not */
/* The figures of docs/kartenorte.md, counted on what is reached with all locks open, exactly as the test counts them on the finished map (the four above also count what nobody can reach, and go by rooms).
 * cells, levels; main: number of the largest level; narrow: ways one cell wide in percent (30-45); straight: straight ways 3-5 long in percent (50); hall (45, 80); pillars: in rows, in one hall (4); loops (6);
 * symmetry of the largest level in percent (80); alike: how much two levels cover each other in percent (60 at most); doors per 1000 cells (30); lifts, crates; pond: cells where one sees water, water: the
 * same times quarters of depth (see WATER); ends, paid: dead ends, those with something in them (80 percent, the kit fills them later); eggs, grouped. Needs the start.
 *     Figures f; b_figures(&f); if (f.pillars < 4) b_pillars(...);          about 1 ms a call: ask once or twice, not in every loop */
typedef struct { int cells, levels, main, narrow, straight, hall, pillars, loops, symmetry, alike, doors, lifts, crates, pond, water, ends, paid, eggs, grouped; } Figures;
static void b_figures(Figures *f);
static void b_range(int *lo, int *hi);          /* the figures for walkable cells of this size: 350-600, 550-900, 800-1300 */
/* The counters s_ndoor, s_nlift, s_ncrate (images included) may be read, too: at most 3 doors per 100 cells, 1 to 6 lifts, 1 crate or more from "puzzles" 1 on. */

/* ================================================================ masses and spaces; all rectangles include both corners */
static void b_fill(int x0, int y0, int x1, int y1, int z0, int z1);     /* solid stone, for buildings, terraces, towers.  b_fill(4, 2, 18, 13, 11, 14); */
static void b_clear(int x0, int y0, int x1, int y1, int z0, int z1);    /* takes everything away: shafts, windows, gaps.  b_clear(11, 5, 11, 5, 12, 13); */
static void b_floor(int x0, int y0, int x1, int y1, int z);             /* floor plates, also as bridge, balcony or roof.  b_floor(10, 8, 12, 14, 12); */
static void b_stain(int x0, int y0, int x1, int y1, int z);             /* the second kind of floor (stains, grating) to mark a spot */
/* A room: its cells become free on levels z .. z+h-1, get plates where nothing carries, and a roof where there is none. The number returned is
 * its name for b_use(). Under symmetry every image is a room of its own with the numbers after it (r, r+1, ...), unless they overlap.
 *     int hall = b_room(6, 6, 16, 14, 8, 2, R_PLATE); */
enum { R_PLATE = 1,             /* floor of plates; otherwise the bare ground (grass, rock) */
       R_SKY = 2,               /* a court: no roof, no complaint about it */
       R_WALLS = 4,             /* walls around it wherever there is only air: rooms above the ground */
       R_ROUND = 8,             /* corners cut off */
       R_ADD = 16 };            /* these cells belong to the room or way made last: L shapes, niches, apses, a passage of several pieces */
static int  b_room(int x0, int y0, int x1, int y1, int z, int h, unsigned how);
/* A corridor one cell wide and high, first along x, then along y.  b_way(3, 5, 9, 11, 8, R_PLATE);  Its ends get finds, its middle single eggs; with a task of its own (T_CELLS ...) it is
 * furnished like a room. Returns 0 if everything on its way was open already. */
static int  b_way(int x0, int y0, int x1, int y1, int z, unsigned how);
/* The shortest way from x, y (dug if it is rock) through the rock to the nearest room on this level that is not connected with it yet; false if there is none. Straight where it can be,
 * never into what b_shut() has closed.  int x, y; if (b_findstairs(1, 1, 21, 21, 5, 8, &x, &y)) b_join(x, y, 5); */
/* A single new cell (foot of a stair, front of a lift) that touches a room is connected already: true, nothing is dug. A cell of a larger room is joined to the nearest one it does not hang together with yet; if there
 * is no such room on the level: true if it hangs together with any. False = not connected, nothing dug. Never digs beside or under a lift shaft. */
static bool b_join(int x, int y, int z);
static void b_keep(int x, int y, int z);        /* nothing may be put here (aisles, places to stand).  Doors, stairs and buttons keep their front free by themselves */
static void b_shut(int x0, int y0, int x1, int y1, int z);      /* this lies behind a lock: b_spot(), b_findstairs() and b_findlift() open no second way into it.  b_shut(0, 0, 6, 4, 8); */
static void b_hollow(int x0, int y0, int x1, int y1, int z0, int z1);   /* a space nobody can enter but which is meant to be seen: it is not walled up */

/* ================================================================ finding room for something */
/* These look through the rectangle for every place where the thing fits (solid rock around it, nothing open is cut) and take one of them by dice (want.safe: the first).
 * They return false when there is none; nothing has been drawn then. Under symmetry the place has to fit at every image; stairs and lifts: better without symmetry. */
typedef struct { int x, y, z, d, x0, y0, x1, y1, w; } Spot;     /* the cell of the opening and the direction one walks in; the free rectangle behind it; its width across */
/* a rectangle w cells across and h cells deep in the rock beside something one can stand on (and that is not kept free), one cell of wall between them for the opening. Draws nothing.
 *     Spot s; if (b_spot(1, 1, 21, 21, 8, 3, 3, &s)) { int r = b_room(s.x0, s.y0, s.x1, s.y1, 8, 1, R_PLATE); b_arch(s.x, s.y, 8, s.d); b_use(r, T_STORE); } */
static bool b_spot(int x0, int y0, int x1, int y1, int z, int w, int h, Spot *s);
/* The free rectangle of a spot as a site of its own: its rows 0 .. h-1, columns 0 .. w-1, the opening in row h; returns the column of the opening. So one function draws a wing at fixed
 * places and at found ones.  if (b_spot(1, 1, 21, 21, 8, 5, 4, &s)) { int o = b_spotsite(&s); b_arch(o, 4, 8, 0); chapel(5, 4, 8); b_end(); } */
static int  b_spotsite(const Spot *s);
static int  b_high(int x0, int y0, int x1, int y1, int z, int most);     /* b_spot() looks at one level only. How high may this room be before it breaks into something above it? 1 .. most.  b_room(0, 0, 4, 3, 8, b_high(0, 0, 4, 3, 8, 2), R_PLATE); */
/* Stairs whose foot lies in the rectangle on level zlow and which end on level zhigh beside something one can stand on. With lx, ly the foot may lie in solid rock: it is dug, its
 * place returned, and it wants to be connected.  int x, y; if (!b_findstairs(1, 1, 21, 21, 5, 8, &x, &y) || !b_join(x, y, 5)) FAIL("Treppe");
 * With NULL, NULL both ends have to be there already: a second way. b_findlift: the same with a lift. Rooms below the stairs stay what they are. */
static bool b_findstairs(int x0, int y0, int x1, int y1, int zlow, int zhigh, int *lx, int *ly);
static bool b_findlift(int x0, int y0, int x1, int y1, int z0, int z1, int *lx, int *ly);
/* The same with more freedom. how: CL_LOW the foot, CL_HIGH the head may lie in solid rock (both are dug and want to be connected, b_join()); CL_OPEN the stairs come up in the middle of an open floor,
 * three cells of it across. The places of foot and head are returned (NULL: not wanted).  int hx, hy; if (b_findclimb(1, 1, 21, 21, 5, 8, CL_HIGH, NULL, NULL, &hx, &hy) && !b_join(hx, hy, 8)) FAIL("Treppe");
 * b_findshaft: a lift, CL_LOW and CL_HIGH only. */
enum { CL_LOW = 1, CL_HIGH = 2, CL_OPEN = 4 };
static bool b_findclimb(int x0, int y0, int x1, int y1, int zlow, int zhigh, unsigned how, int *lx, int *ly, int *hx, int *hy);
static bool b_findshaft(int x0, int y0, int x1, int y1, int z0, int z1, unsigned how, int *lx, int *ly, int *hx, int *hy);
static bool b_niche(int x, int y, int z, int d, int sign);      /* a niche one cell deep in the wall one looks at from x, y in direction d, a sign on its back wall; false if the wall is too thin.  b_niche(5, 9, 8, 3, SG_EYE); */
static int  b_niches(int longest, int sign);                    /* near the end of a place, outside of every site: straight passages longer than this get a niche in their middle, so that no way is without a rhythm.  b_niches(7, SG_WHIRL); */

/* ================================================================ trying something out */
/* b_save() keeps everything that has been built, b_undo() brings it back as often as wanted; four slots, for one attempt only. The dice are not turned back, so the next try is another one.
 * What the place itself remembers (its own struct) it has to keep itself.
 *     for (int t = 0; t < 5; t++) { b_save(0); if (wing(t) && b_sound()) break; b_undo(0); } */
enum { SLOTS = 4 };
static void b_save(int slot);
static void b_undo(int slot);
/* Is what stands so far in order? Built properly, every room and lift reached on dry feet with all locks open, no traps (if the exit is there). Needs the start; rooms still to be connected make it false.
 * b_solved(): also every lock needed, solvable in every order, nothing behind a treasure lock to be had without it: needs the exit and all solutions. Both change nothing, g_genwhy says what is wrong. About 1 and 4 ms */
static bool b_sound(void);
static bool b_solved(void);

/* ================================================================ things that stand */
enum { P_STONE,                 /* a column of wall, h levels high */
       P_STATUE,                /* what the setting has: tree, statue, mast; one level high */
       P_PIPE,                  /* a round pipe, h levels high; neighbours form a fence */
       P_FIELD };               /* a force field that stays: window, cage, glass floor (then put it one level below the floor) */
static void b_put(int x, int y, int z, int h, int what);                /* b_put(8, 9, GROUND, 1, P_STATUE);  Leaves alone what is kept free */
static void b_pillars(int x0, int y0, int x1, int y1, int z, int h, int step, int what);     /* a grid of them every `step` cells, beginning at both corners. Columns of stone need two free cells to the wall:
                                                                                                with one the hall falls apart into passages and is no great hall any more. Statues and pipes may stand nearer */
static void b_fence(int x0, int y0, int x1, int y1, int z, int h, int what);                 /* only the outline of the rectangle, for cages, balustrades, hedges */

/* ================================================================ water */
/* THE SLIDER HOLDS: want.water 0 = no water at all; 1 and 2 = water one sees on the way, "deep" more of it. Counted are cells with open water that somebody can stand in or beside (Figures.pond): at least 8, 10, 12
 * by size, "deep" 16, 20, 24 of them and on average half a cell deep. Where a place stays below that the kit floods one of its lower levels by itself: a stopgap, it knows nothing of the plan. b_wet(q) does
 * that at once: everything that is open on one level below the ground and hangs together, without holes in its floor; returns the cells of water there are then, 0 = no such level. */
static int  b_wet(int q);
/* Water whose surface lies at the edge of floor z: q quarters of a cell deep (1..4 one level down, 5..8 two levels, up to 12 three). Always closed, because it is dug.
 * With q > 3 people swim or walk below: give every pool a flight of steps, and put something at its bottom.  b_pool(4, 12, 8, 17, GROUND, 8); */
static int  b_pool(int x0, int y0, int x1, int y1, int z, int q);        /* returns the room at the bottom: finds lie there, b_use(pool, T_POOL) gives it its animals */
static void b_poolsteps(int x, int y, int z, int d);            /* steps from the bottom of the pool up to floor z; x, y = the cell at its edge where one gets out, d = the way one walks up */
static bool b_shore(int x, int y, int z);                       /* the same for water of any shape: finds a place at the edge of the water round x, y itself; false if the lake is too small */
/* Pools of other shapes: b_pooladd() adds a rectangle to the pool made last, as deep as that one (L, cross, ring; also after b_lake), b_lake() makes a ragged one with these half widths. It is a room like
 * b_pool() (0: no place for a single cell), BL_LAKE of b_blot() is not.  int p = b_pool(4, 4, 9, 6, 8, 4); b_pooladd(4, 7, 5, 10); b_use(p, T_POOL);    int l = b_lake(11, 11, 4, 3, 8, 4); */
static void b_pooladd(int x0, int y0, int x1, int y1);
static int  b_lake(int cx, int cy, int rx, int ry, int z, int q);
/* At most 24 calls a map. */
static void b_flood(int room, int q);           /* a room that lies lower than all its entrances (steps lead down into it): q quarters of water in it */

/* ================================================================ stairs */
/* Two cells for one level: (x,y) the lower half on level z, the next cell in direction d the upper half; one arrives on level z+1 two cells further.
 * n flights in a row.  b_stairs(11, 9, 8, 2, 3);  from level 8 up to 11, going south, six cells long */
static void b_stairs(int x, int y, int z, int d, int n);
static void b_steps(int x0, int y0, int x1, int y1, int z, int d, int n);       /* the same as wide as the rectangle of its lowest row: outside stairs, tribunes */
/* Winding stairs round a pillar in a shaft of 3 x 3 cells with the north west corner x, y: in at the corner (x, y) on level z, n levels up (four are one turn),
 * out at the corner *tx, *ty on level z+n.  int tx, ty; b_spiral(4, 4, 5, 6, &tx, &ty); b_way(tx, ty, tx, ty + 4, 11, 0); */
static void b_spiral(int x, int y, int z, int n, int *tx, int *ty);

/* ================================================================ doors, lifts, teleporters */
static void b_door(int x, int y, int z, int d);         /* a plain door one walks through in direction d (or back). Makes itself a neck: walls beside it, a lintel above */
static void b_arch(int x, int y, int z, int d);         /* the same without a door: an open frame. The cells in front and behind are dug free, too, so not over a hollow whose roof has to stay. Use it for most passages, a map stands three doors per 100 cells at most */
static void b_oneway(int x, int y, int z, int d);       /* opens only for those who come in direction d (a switch lies before it): the way back out of a wing */
/* A lift in the shaft x, y from level z0 to z1. d0, d1: the side of the shaft where one steps out below and above. Call buttons outside and buttons inside come along;
 * the cells in front have to be open and the other sides of the shaft closed. Returns its number.  b_lift(17, 5, 6, GROUND, 3, 2); */
static int  b_lift(int x, int y, int z0, int z1, int d0, int d1);
static void b_teleport(int x, int y, int z, int tx, int ty, int tz);    /* one way: from the block at x,y,z to the free cell tx,ty,tz. Two of them make a pair */

/* ================================================================ locks: what is closed, and what opens it */
/* Every lock has exactly one solution, given by one of the calls below, and every lock has to be needed: the kit takes away one solution after the other and tries to reach
 * the exit all the same, also swimming, climbing, jumping (somebody who runs crosses a gap of one cell!) and with crates. Treasure rooms: b_extra().
 *     int s = b_lock(LK_WALL, 11, 6, 12, 0); b_button(s, 3, 9, 7);          // the button in the wall 3,9,7 lets the wall 11,6,12 vanish */
enum { LK_KEY,                   /* a door that wants a key (at most 6), it stands open from then on */
       LK_SWITCH,                /* a door only the switch opens, and it stays open */
       LK_WALL,                  /* a block of wall that vanishes */
       LK_FIELD,                 /* a force field that goes out; as a main lock once per map */
       LK_FLOOR,                 /* two plates of a bridge: x, y and the next cell in direction d. A button brings one when pressed and the other when pressed again, a floor switch
                                    one when somebody steps on it and the other when he leaves it. One missing plate is no obstacle, at a run people jump over it */
       LK_EGG };                 /* no lock at all: an egg at that place that sleeps until the switch wakes it; under symmetry also one at its image, a floor switch wakes both (on it, off it) */
static int  b_lock(int what, int x, int y, int z, int d);       /* d: the way one walks through. Doors, walls and fields make themselves a neck as b_door() does */
/* What a switch has opened stays open, pressing it again does no harm. b_also() gives that second time a use, before the solution is given: when one steps off the floor switch again, or presses the button once more. LK_WALL, LK_FIELD (a wall or field at x, y that goes away),
 * LK_FLOOR (one plate that appears), LK_EGG (an egg that wakes up). Only for locks of one cell without a key, not with crates.  int s = b_lock(LK_FIELD, ...); b_also(s, LK_EGG, 4, 9, 8); b_plate(s, 7, 9, 8); */
static void b_also(int lock, int what, int x, int y, int z);
static void b_extra(int lock);                                  /* only a treasure behind it, or a short cut: the way to the exit does not need it. The treasure may not be had swimming or jumping past the lock */
static void b_key(int lock, int x, int y, int z);               /* its key, in a container at this place; guards will gather there */
static void b_button(int lock, int x, int y, int z);            /* a button in this cell of wall, pressed from any open side */
/* the same for whoever stands at x, y and looks in direction d: in the wall before him or, where one could press that from another room, in the one beside him, or in a block that takes the place of x, y.  b_press(s, 3, 0, 8, 0); */
static bool b_press(int lock, int x, int y, int z, int d);
static void b_plate(int lock, int x, int y, int z);             /* a floor switch, works when somebody steps on it, and for good; the way has to lead over it */
/* A crate that has to be pushed onto a switch at the end of a lane one cell wide: x, y the cell before the crate, d the way it is pushed, n cells of lane (2 or more).
 * Nobody can get stuck in it, so it is fit for the main way.  b_crates(lock, 5, 9, 8, 1, 4); */
static void b_crates(int lock, int x, int y, int z, int d, int n);
static void b_crate(int x, int y, int z);                       /* a crate one can push about (32 at most with those of the lanes): cover, stores, small treasures */

/* ================================================================ signs */
enum { SG_NONE, SG_EXIT, SG_EXITL, SG_EXITR, SG_LOCK, SG_OPEN, SG_WARN, SG_RAYS, SG_FOOD, SG_HOLD, SG_LASER, SG_FUSION, SG_PUSH, SG_WHIRL, SG_EYE, SG_WATER, SG_MONSTER, SG_ASK, SG_STORE,
       SG_NO0, SG_NO1, SG_NO2, SG_NO3, SG_NO4 };             /* what they mean; the picture depends on the setting. EXIT never lies: L and R change sides when the map is mirrored */
/* About 20 signs a map as in the original: the kit takes the rest away again, first those that are only for the eye, last those of rooms and locks; EXIT, numbers and buttons always stay. An empty niche gets a
 * statue instead. Pictures that do not exist in a setting are left out: FOOD only in the station, STORE only alien and spaceport, LASER and FUSION not in forest and ruins, OPEN not alien and spaceport,
 * NO0 and NO4 not alien. So: few signs, each where it says something. */
static bool b_sign(int x, int y, int z, int what);      /* on every open side of this cell of wall; false when there is no wall */
static void b_beside(int x, int y, int z, int d, int what);     /* on the walls left and right of an opening x, y, seen when one walks through it in direction d */

/* ================================================================ start and exit */
/* The four stand at the corners of the rectangle and look in direction d. The game turns them to where they see farthest, so the way ahead has to be open (4 cells or more);
 * to the sides and behind them the kit puts trees or statues where the view would be longer (it fails with "Startblick" if nothing may stand there).  b_start(10, 18, 12, 20, GROUND, 0); */
static void b_start(int x0, int y0, int x1, int y1, int z, int d);
static void b_exit(int x, int y, int z, int d);         /* the exit in a niche that is open to the side d; EXIT to the left and right of the niche */

/* ================================================================ natural shapes; all of them respect symmetry and leave alone what is a room or kept free */
/* The edge of the map eats into open ground (rooms with R_SKY), so draw that first, then b_keep() what has to stay, then this: */
static void b_rim(int what, int depth, int top);        /* the edge of the map: P_STONE rock up to level `top` in steps, P_STATUE trees; at most `depth` cells deep.  b_rim(P_STONE, 3, 14); */
static int  b_cave(int x0, int y0, int x1, int y1, int z, int h, int full);     /* a cave with ragged walls inside the rectangle, `full` percent of rock (40..50); always one piece round its middle */
static int  b_tunnel(int x0, int y0, int x1, int y1, int z, int bend);  /* a winding passage between two points; bend 0 straight .. 100 wild */
enum { BL_ROCK, BL_TREES, BL_PLATES, BL_STAINS, BL_LAKE, BL_DEEP };     /* the lakes are one or two levels deep and filled to the edge of floor z */
static void b_blot(int cx, int cy, int rx, int ry, int z, int what);    /* a ragged patch with these half widths.  b_blot(6, 15, 3, 2, GROUND, BL_LAKE); */

/* ================================================================ the mission: beats, tasks, and what the sliders make of them */
/* Rooms made after this call belong to the beat; a name that was there before goes on with that one (its figures stay). At most 14 beats. fight 0 none, 1 single ones, 2 a small group, 3 full rooms, 4 the strongest group of the map; stock 0 nothing .. 3 a store.
 * They are shares: the number of eggs and containers of the whole map comes from the sliders.  b_beat("Krypta", 3, 1); */
static void b_beat(const char *name, int fight, int stock);
/* What the room is for decides where eggs and containers stand, and brings its own furniture. */
enum { T_NONE,                  /* stays empty */
       T_WAY,                   /* corridor: finds in dead ends, single eggs */
       T_REST,                  /* a pause: supplies, never eggs */
       T_STORE,                 /* containers in rows */
       T_NEST,                  /* eggs close together, farthest from the door */
       T_HALL,                  /* eggs along walls and pillars, in step */
       T_GUARD,                 /* eggs around the solution in this room (key, button, switch) */
       T_CELLS,                 /* one in every niche */
       T_GARDEN,                /* trees or statues in a grid, eggs between them */
       T_GRAVES,                /* rows of remains and containers, eggs between them */
       T_GEAR,                  /* pipes along the walls */
       T_POOL };                /* the bottom of a pool 4 quarters deep or more: finds, and if one of the two families of b_family() is number 17 its animals, too */
static void b_use(int room, int task);          /* also for the images of the room; call it again with r + 1 to give the other side another task */
static void b_alone(int room);                  /* this room gets exactly one egg, whatever its beat says: the first meeting */
/* The two families of monsters of the map (1..19, pictures MonstersGfx, lives: docs/kartenorte-anleitung.md); without this call those of the original map of the setting, which are often
 * the wrong ones. `weak` is everywhere, so it has to be one of 20-300 lives: 1 4 8 9 10 11 12 16 18. `strong` (400 and more) comes in packs of three to six into rooms of 6 to 45 cells of
 * the beats 3 and 4, those with T_GUARD first, as long as the map may have so much life (LIVES in bau.c); how strong each pack is in the end, temper() there decides (HARMS, measured by playing). 17 swims and appears in T_POOL only. */
static void b_family(int weak, int strong);
static void b_box(int x, int y, int z, int id, int n);  /* a container with a certain thing (number of the original, n rounds) at a certain place; id 0 = whatever fits */
static void b_egg(int x, int y, int z, int fight);      /* one egg at a certain place, as strong as in a beat with this number */
static bool b_ok(void);                         /* the last line of a place: false when one of the calls could not be carried out (reason in g_genwhy) */
#endif
