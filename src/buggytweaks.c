/* BuggyTweaks: fixes for Buggy (Gremlin Interactive, 1998, PC CD, bug.exe).
 *
 * Game speed. The game's frame limiter (FUN_00404760) waits in a busy loop on GetTickCount until enough 14 ms logic
 * steps have passed (2 per frame in a race, so about 35 fps), runs that many steps and drops the time left over.
 * The race then ran at about 57 steps per second, changing with the frame rate and the monitor. The mod replaces
 * the waiting part: steps of exactly 1/LogicRate s (60) measured with QueryPerformanceCounter, keeping the time left
 * over. The game builds one frame per step; how many of them are shown is the frame rate's matter (below) and never
 * changes the speed.
 *
 * 3dfx renderer on a 32-bit desktop. The Glide renderer opens the game windowed (a Voodoo card drew over it), so its
 * DirectDraw setup uses the desktop's depth, and the game refused anything but a 16-bit desktop, which modern
 * systems no longer offer: it showed "Please Select a 16Bit Windows Depth" and its windowed setup failed half way.
 * Two jumps accept the 32-bit desktop (the Glide output, through dgVoodoo2 here, does not depend on it).
 *
 * Quitting. When the game quits, ExitProcess unloads every DLL; dgVoodoo2's Glide2x.dll then releases its video
 * output, which under Wine blocks while the loader lock is held, so the game hung with its window on screen. By
 * then the game has saved and shut down everything of its own, so the mod ends the process at once.
 *
 * Wide screens (3D). The game projects like the PlayStation's GTE onto a virtual 320x256 screen with a projection
 * distance H = 160, the same for x and y; the renderer scales that screen to the chosen resolution, and dgVoodoo2 to
 * the desktop (or to the shape its settings keep). On a wider picture it is stretched. For Hor+ the 164 places that
 * compute the screen x (H * view x / z, all "mov eax,[0xAE58E4]; imul eax,[0xAE58BC]") read the mod's own H / k
 * instead, k being the shape of the presented picture over 4:3; y keeps H. The camera's culling (half width of the view for the ground tiles, radius of
 * the cone for objects) widens to match, so nothing vanishes at the new edges.
 *
 * Shape of the picture (INI Aspect). With the 3dfx renderer the shape is what dgVoodoo presents, read at start from
 * dgVoodoo.conf next to the game (dgVoodoo applies it at start too): ScalingMode "stretched" fills the desktop, the
 * "stretched_4_3" modes give 4:3; with the others the picture keeps the shape of [Glide] Resolution: WxH is that
 * shape, "desktop" and "max" the desktop's, and "unforced", a multiplier ("2x") or integer scaling ("max_isf") the
 * game's own 4:3 (no Hor+). Without that file, or with another renderer, the desktop's shape is used. INI Aspect =
 * w:h or a number overrides all of this.
 *
 * Wide screens (2D). The game walks each drawing list with FUN_004929A0, which hands every primitive to the
 * renderer; the 3dfx renderer (r_3dfx2.dll) turns it into float screen vertices appended to one batch, drawn at the
 * end of the frame. The lists of the race overlay (HUD, pause menu) and of the front-end menus are walked by their
 * own calls (0x40B769, 0x47C300, 0x47E2E9): after each, the polygons it added are narrowed towards the screen's
 * centre by 1/k, back to their 4:3 shape. The 3D lists are not touched; full-width fades keep their width.
 *
 * Subpixel precision (3D, like PGXP on PlayStation emulators). The game keeps screen coordinates as whole units of
 * its 320x256 screen (12 pixels each at 3840), so vertices snap from unit to unit and the 3D trembles. With
 * Subpixel = on every 3D screen coordinate is S = 8 times larger: the projection (H * S for x and y), the screen
 * centre, the near-plane branch, the clamps, the off-screen rejects and the quad bounds test. While the 3D lists are
 * walked (0x40B6EC, 0x40B743) the 3dfx renderer's scale is divided by S, and its draw offset and clip window
 * multiplied by S; the 2D lists see the normal values. What else the 3D lists hold in screen units follows: the sky
 * grid (rotated at S times the resolution), the sizes of particles and flares (their H), the flares' and light
 * trails' own screen centre, the trails' width and lengths. Coordinates still fit the int16 pairs of the primitives
 * (1024 * S). H itself (0xAE58E4) keeps 160: the near test and the level of detail read it. All or nothing, and
 * only with the 3dfx renderer (config.dat), the only one whose scale the mod changes.
 *
 * Perspective-correct texturing (3D). The game maps textures affinely, as the PlayStation did, so they swim on large
 * polygons near the camera. The depth is lost after projection, so it is recorded there: each of the 164 projections
 * notes the screen point and W = H / z in a table (also where the point lands after the subdivision path's clamps).
 * When the 3dfx renderer draws a textured polygon of the 3D lists and every vertex is in the table, its u, v are
 * multiplied by W before clipping (screen-space interpolation of u * W and W is then perspective-correct), the
 * renderer's UV shrink is done on the whole polygon's vertices first, and after the walk each vertex gets oow = W
 * (the polygon's largest = 1) for Glide. Polygons with an unknown or ambiguous vertex stay affine (one W for all).
 * Needs Subpixel and the frame limiter patch (it counts frames).
 *
 * Subdivided polygons. The game cuts a polygon near the camera into 4x4 cells (six subdividers), and the renderer
 * moved each cell's u, v 1 texel towards the cell's own centre: the texture did not go on from cell to cell (a broken
 * mosaic on near walls). Without any inset, bilinear filtering shows lines of the neighbouring image. The mod hands
 * each subdivider a copy of the parent's four u, v already moved 1 texel towards the parent's centre, as the renderer
 * does to a polygon left whole, notes the cells the subdivider adds to the list, and the renderer leaves their u, v
 * as they are. Needs the perspective correction's renderer hooks.
 *
 * Steady camera. The game's follow camera never settles: its smoothing with integer rounding alternates between two
 * poses on every frame (standing beside a wall too, at any step rate), which subpixel precision makes visible as a
 * shimmer of walls and a judder at speed. For drawing only, the camera's position and matrices are the mean of this
 * frame's and the previous one's, and it moves only once that mean is a little away (the camera also sways slowly at
 * rest): from the first scene builder (the sky, 0x40A6C0) to the call after the last one (0x40A8B1), then the game's
 * values are put back. Its smoothing, physics and logic never see the drawn pose. The second and third matrices are
 * the transpose of the first and that with the y row scaled: they are made from the drawn first one, as the game makes
 * them (averaged on their own, the scaled row's rounding kept one entry alternating). The trembling is not always
 * two frames long: standing near a wall with the car creeping, the drawn picture still moved by a fraction of a pixel
 * every two frames (a cycle of four, which the mean of two lets through; the floor's thin lines shimmered). While
 * the last four poses are close together, their mean is taken instead, which cancels cycles of two and of four.
 *
 * Fine camera. The game moves the world to the camera in whole world units only (the camera's position and the
 * objects' are 4096 = one unit, and the fraction is dropped before the rotation; the rotated offset is truncated
 * too): whenever the camera's whole part changed, everything near it jumped by a unit, and slow motion went in
 * steps. For drawing only, the dropped part is put back where the 3D is projected with subpixel precision: the nine
 * places that rotate an offset (FUN_00493360) into the translation added to every vertex also record the difference
 * to the exact one, in 1/256 view units, and every projection made with that translation adds it. The game's integer
 * view coordinates (near test, draw order, culling) are unchanged.
 *
 * Fine subdivision. The subdividers build a 5x5 grid from a polygon's four corners (two of them bilinear, four as the
 * two triangles of one or the other diagonal) in whole model units (and its u, v, always bilinear, in whole texels),
 * each step a quarter truncated towards zero: points a few units (and texels) off the parent's edges and surface, so
 * near ground showed seams and cracks. The rotation of every vertex is truncated to whole view units too (R * v >> 12,
 * inline in all the drawing code), so points on a straight edge left it, by a different amount as the camera turned.
 * For drawing only, every projection made from a model vertex redoes the rotation with its fraction, and in a
 * subdivision with the grid point's exact position (from the parent's corners, in 1/16 units); the renderer gets the
 * cells' exact u, v (1/16 texel) with the same inset as a whole polygon; and the cells' screen clamps are the whole
 * polygons' (-0x400..0x400; at -160..480 x -160..416 they bent the edges of large near cells). The game's integer
 * coordinates, grid and tests are unchanged.
 *
 * Planar subdivision. A polygon left whole is drawn as two triangles (the renderer's fan splits it from the parent's
 * point 0 to 24, or from 4 to 20 for subdividers 2 and 5, whose callers order the vertices so), but subdividers 0
 * and 3 fill their grid bilinearly: a polygon that is not flat changed shape when the game started or stopped
 * splitting it, so slopes moved as the car came closer. For drawing only, the grid points and their u, v now lie on
 * the whole polygon's two triangles (the heights the game gives the inner points come from the four corners only, so
 * no detail is lost). Subdividers 0 and 3 also split the cells along the parent's diagonal the other way, which would
 * fold them off those triangles: their vertices are turned by one. The cells' colours, which the game makes
 * bilinearly, become the whole polygon's at the same places (screen-linear, as the renderer takes them), or shading
 * jumped at the switch.
 *
 * Both halves. A ground quad left whole whose one triangle faces away is drawn without it (the game collapses a vertex;
 * subdividers 1 and 2's callers), but split into cells it is drawn entirely: by the slopes, far quads showed what was
 * behind them until the car came close. The game itself keeps both halves on one level (0x4A00C0 = 0x67); the mod
 * takes that path on every level.
 *
 * Near clipping. The points the game draws with its near branch (moved to NearPlane) or clamps to -0x400..0x400 are not
 * where they belong, and their W is wrong, so walls and ground beside and behind the car warped as it moved. The exact
 * view coordinates of every projected point are recorded with its screen point too. A textured polygon with such a
 * vertex is rebuilt for drawing: clipped in view space against the plane z = NearClip (u, v and colour interpolated
 * there, the renderer's two triangles kept), each vertex projected exactly with W from its true z, and that polygon is
 * what is clipped to the screen. Untextured polygons are drawn as before. Needs the perspective correction.
 *
 * Screen clipping. The renderer's clippers treat a polygon as one ring and draw what is left as a fan from its first
 * vertex, so a quad crossing a screen edge lost its two triangles, and on a quad that is not flat (in space or in u, v)
 * the texture inside moved with the crossing points: near walls, slopes and ground swam. Its UV shrink, towards the
 * mean of the clipped vertices, slid them too. Textured 3D polygons are now clipped here: each of the two triangles on
 * its own, and the two pieces joined into one ring that starts on their diagonal, so the renderer's fan draws exactly
 * them. The renderer's clip rectangle is one unit wider meanwhile, so it passes the polygon unchanged.
 *
 * Steady cars. The cars never settle either: with a steady camera their bodies, wheels and shadows shimmer (the
 * physics round to integers every frame; the wheels are placed from the body's position in whole world units). Each
 * car is drawn (FUN_0043F21B) from the mean of its last two poses, with the same kind of dead zone, and gets the
 * game's values back as soon as it is drawn. A car that is nearly still is drawn from the mean of its last four
 * poses, as the camera is (its antenna stays at two). Each matrix moves as a whole on its rope, so a wheel turns without
 * shearing. (In the hub world's second area a car that looks parked creeps on and its wheels turn slowly, as on
 * PlayStation: that is kept.)
 *
 * Exact cars. A projected point is kept as a whole number of subpixels (an eighth of an original unit, about 1.5
 * pixels at 3840 wide), so as a wheel turned slowly each of its corners stepped at its own moment and the small wheel
 * and its tread seemed to deform. The textured polygons added while a car is drawn (body, wheels, shadow) get their
 * screen positions from their own projections' view coordinates, fraction kept: after the walk each batch vertex is
 * moved by less than a subpixel or so from where the game had it (a vertex made by clipping by the mean of its edge's
 * ends, at its place along the edge). The same point gives the same position in every polygon. Drawing only: the game's
 * coordinates, tests and clipping are unchanged. Needs the perspective correction.
 *
 * Start-up hang. The game creates a worker thread (FUN_00491880, start routine 0x491210) and may suspend it
 * (FUN_00491960, SuspendThread) right after. Under Wine a new thread first runs its start-up code holding the DLL
 * loader lock; suspended there, it kept the lock, and the main thread waited for it forever when it created the
 * window (about one start in six). The thread now starts in the mod, which notes that its start-up is over, and the
 * game's SuspendThread waits for that note (at most a second) before suspending it.
 *
 * Depth buffer. The game draws in ordering-table order (painter's algorithm, one place per polygon), so a polygon could
 * be drawn over a wall in front of it (the save panel on the hub world's floor, seen through walls). The renderer opens
 * Glide with an auxiliary buffer but never uses it: it is now a Z buffer (ooz from each vertex's W, apart from the
 * texture's oow, which is unchanged) for the polygons of the 3D lists whose vertices all have a recorded depth. The
 * order stays the game's. A polygon wins over what is there unless it is farther by more than DEPTH_TOLERANCE, so
 * coplanar ones (decals, shadows) keep the painter's order: it is drawn testing with its depth pulled that much
 * nearer, and an opaque one is drawn once more, depth only, with its true depth. Semi-transparent ones do not write
 * depth. Everything else (sky, effects with unknown points, HUD, menus, images) is drawn as before, without test or
 * write. Needs the perspective correction.
 *
 * Own depths. Different points are often drawn at one screen point (something hidden behind a wall, thousands of times a
 * second), and looking a vertex up by where it was drawn could then give it the other point's depth: the polygon turned
 * affine for a frame (textures flickered), or a near corner of a slanted one took the depth behind it (a smeared
 * texture and a hole for one frame). The game projects a polygon's vertices and then adds it to its list (FUN_00407EC9),
 * so the mod notes at that moment how many projections there have been, and each vertex is looked up among the last ones
 * before it; only a vertex not found there is looked up by its screen point alone.
 *
 * Depth draws. The second, depth-only draw of an opaque polygon (see Depth buffer) makes dgVoodoo end its batch and
 * change state twice for each polygon. Its only effect is on the depth test of polygons drawn later, so it is left
 * out where no later one could fail against it: none that overlaps it on screen is farther by more than the tolerance
 * anywhere (decided from the whole batch before its first draw). The others are not drawn right away either: they
 * wait until the first polygon that could fail against one of them, and go together with one change of state (depth
 * writes keep the nearest value, so their order does not matter). The picture is the same (INI DepthSkip).
 *
 * Renderer state. The renderer sets colour, alpha and blend modes and the texture again for every polygon of the
 * batch, and each of those calls costs in dgVoodoo; a call that would set what is set already is left out (with the
 * depth buffer's hooks), each of the three calls of a mode change on its own. Waiting depth draws are drawn without the
 * blend calls (no colour is written; the colour combine only when the chroma key's input changes).
 *
 * Sorting by texture (INI SortByTexture, with the depth buffer's hooks). Each change of texture or mode ends dgVoodoo's
 * batch, so the renderer's batch loop is replaced: polygons of the same state are drawn one after another. The batch is
 * cut into runs of one state; a polygon joins the latest earlier run of its state instead of starting a new one only if
 * moving it before every polygon drawn since cannot change a pixel: the two share no area on screen, or both are in the
 * depth buffer and the nearer one is fully opaque and everywhere nearer by more than DEPTH_TOLERANCE (the farther one
 * then fails against it or is drawn over, whichever comes first). Everything else that overlaps (semi-transparent,
 * coplanar, drawn without depth, HUD) keeps the game's order. The look back is bounded (SORT_RUNS, SORT_CHECKS).
 *
 * Frame rate (INI NativeFPS and FrameRate). The display's ticks, NativeFPS or FrameRate a second, are laid over the
 * logic steps with exact integer places (Ticks), so nothing drifts. NativeFPS = 30 or 35 are the game's own frames
 * only: a step's frame is shown when a tick falls in its time on screen (every second step at 30; 7 of 12, unevenly,
 * at 35), and a step that is not shown is not drawn either: its 3D and 2D lists are not walked (DrawOTag3D,
 * ShownOTag2D) and the flip that would have shown it is left out (ShowFrame). Its logic and scene building run as
 * always. In races, the pause menu, split screen and network games alike; the front-end menus stay at 60.
 *
 * Interpolation (FrameRate, only with NativeFPS = 60). Each tick in a step's time gets a frame: the step's own at its
 * start (alpha 0), and at any other place one rendered for real with the camera and the cars that fraction of the way
 * between the last two steps' drawn poses. A step whose start has no tick is not drawn by the game (at 75, three
 * steps of four: all their frames are intermediate ones). The game draws a step's frame and shows it at the next step
 * (PutDispEnv, right after the limiter), so the time in between is free for them and no delay is added. At the
 * limiter's return (the three calls in FUN_00407F8E), with the next step's frame already built: the finished frame is
 * shown, and for each intermediate one the game's data goes back to what it was when that step's scene building
 * started (so every counter, particle, sprite animation and random number is the same), the three 3D builders run
 * again (sky, world, effects) with the poses in between into the other buffer's ordering table and primitives, the
 * list is walked as the game does, the game's data is put back, and the step's own 2D list (HUD, pop-ups) is walked
 * as it is. Sounds are not started again. Races only: menus, pause, split screen, network games and camera cuts show
 * the step's own frames.
 *
 * Pacing. Times from the moment a step falls due (16.7 ms apart at 60): a tick at place p of the step is due p / fps
 * of a step later. With the render thread each swap carries its time and that thread holds it until then, while the
 * game's thread goes on (rendering the next intermediate frame, drawing the step's frame, running the logic), at most
 * two swaps ahead: at 75, 144 or 165 the frames are 13.3, 6.9 or 6.1 ms apart although the steps are not a multiple
 * of that. Without it the game's thread waits itself, and shows a frame earlier when its own work needs the time, so
 * rates that are not multiples of 60 are less even. An intermediate frame is left out only when what is late already,
 * plus its usual cost, plus the game's own usual work, would make the next step more than an eighth of a step late
 * (the 75th percentile of the last 32, so one hitch does not count), and never the only frame of a step's time. It is
 * shown late rather than dropped, and never closer to the frame before than 3/4 of the spacing.
 *
 * Render thread (INI RenderThread). dgVoodoo2 does the work of every Glide call on the thread that makes it, the
 * game's only thread. With RenderThread = 2 the renderer's Glide function pointers (the mod's own calls go through
 * them too) lead to proxies that write each call, with a copy of what it points to (vertices, texture information and
 * texels), into a ring; a second thread makes the calls in the same order. Buffer swaps are queued like the rest (with
 * their display time, see Pacing); the game's thread waits only while more than one frame is queued (two when the
 * swaps carry times), while the ring is full,
 * or for a call that answers (the Glide state, the screen copy), and it lets sent window messages through meanwhile.
 * grSstWinOpen, grSstWinClose and grSstControl stay on the game's thread (the window is its), after the queue is
 * empty. Before the renderer shuts Glide down, and before the process ends, the queue is emptied too. 1 makes each
 * call at once from the same record (to check the copies), 0 leaves the renderer's pointers as they are.
 *
 * Field of view (INI FieldOfView, degrees across, 60 to 170; auto = the view Hor+ gives the screen: 90 at 4:3, 106 at
 * 16:9, 139 at 32:9). Below it the drawn 3D is zoomed in around the screen centre. Above it the projection distance
 * itself is shortened, for x and y alike, so the game's screen, clamps and screen tests stay as they are; only while
 * the race's scene is built and its 3D lists are walked. The culling follows: the camera struct's half width, half
 * height and radius, and the four corners FUN_0040DD50 bounds its walk of the map with. The game makes those corners
 * by turning one vector of the length to a corner, which falls short of the wanted depth by more the wider the view
 * (under a third of it at 170 degrees): when the view is widened the mod writes the true corners, at the depth the
 * screen's own view reaches. They are kept in 1/16 units instead of 1/4 (int16). The sky is a screen-space backdrop
 * and stays; the 2D lists are not touched. Widening needs the steady camera's hooks.
 *
 * Pause menu. The game's pause menu (FUN_00460768; the highlighted item in 0x4A23DC, 1 to 6, 0 closed; drawn by
 * FUN_00460258) gets BUGGYTWEAKS (7), shown before the game's QUIT, and in a race or level an item 8 after it, with
 * the game's own words for the hub world's QUIT (string 10), which quits to the desktop. In the hub the
 * game's QUIT already does that, and in a level it goes back to the hub. The game's numbers stay (6 quit), QUIT is
 * drawn one line lower, the panel is one or two lines taller, and after the game's own up and down the mod corrects
 * the steps whose order changed (language, BUGGYTWEAKS, quit, item 8 and the wrap round). Nothing happens on Enter for items 7 and 8 in the game's code. Enter on item 8 ends the process at
 * once (see Quitting). Enter on item 7 opens the mod's page, drawn and driven by the mod with the same text, panel,
 * sounds and inputs, in the game's language; the game's menu code does not run meanwhile. The page holds the options
 * that can change while the game runs; INTERPOLATION is dimmed and does nothing unless FPS is 60.
 *
 * INI and menu. A change in the menu is written to the INI at once (only the value on the key's line: comments and
 * layout stay). The INI's time stamp is looked at once a second (in the limiter, before its wait), and a changed file
 * is read again: LogicRate, NativeFPS, FrameRate, SteadyCamera, SteadyCars, DepthBuffer, DepthSkip, SortByTexture,
 * PauseMusic and FieldOfView take effect at once, the other keys at the next start. So that they can be switched, the camera, car,
 * interpolation and depth hooks are installed even while their option is off.
 *
 * Music (INI MusicFiles). The game's music is the CD's audio tracks 2 to 11, played through MCI's "cdaudio" device and
 * the mixer's CD line: without the disc there was none. With Music\Track02.ogg to Track11.ogg next to the mod
 * (tools/extract-music.sh makes them from a disc image), bug.exe's imports of mciSendCommandA and of the eight mixer
 * functions lead to the mod, which is the CD drive and the mixer for it: an audio CD of 11 tracks, track 1 data, so
 * that the game's numbers stay. The game uses: open (cdaudio by type number), time format TMSF, status (media present,
 * number of tracks, a track's type and length, mode), play from a track to the next one (for the last one: to its
 * length, in whole seconds), stop and close; and it sets the volume of the mixer's CD line, 0 to 65535 (applied to the
 * samples, linearly; the system's volume is not touched). Its limiter asks for the mode on every frame and starts the
 * track again whenever it is not "playing", so a track that ended reads "stopped" and loops as from the disc. A thread
 * of the mod decodes and plays (waveOut, 4 buffers of 40 ms); the game's thread only leaves it a command. Without all
 * ten files (or with MusicFiles = off) the game's own CD audio plays and its mixer calls go to winmm as before (see CD
 * volume). The game's second set of MCI and mixer calls, for MIDI music, is never called.
 *
 * Music in the pause menu (INI PauseMusic: off by default, as in the PC game; on, as on PlayStation). While the game's
 * pause menu is open the music waits where it is and the mode still reads "playing", so the game does not start the track again. With the disc's own audio
 * the CD is paused and resumed through MCI. The menu counts as open while its item is not 0 and its frame ran in one
 * of the last steps (the item can stay set when a level is left from it).
 *
 * Credits. src/stb_vorbis.c is Sean Barrett's Ogg Vorbis decoder (https://github.com/nothings/stb), public domain or
 * MIT (its licence is at the end of the file), unchanged. It is compiled on its own, without warnings and outside the
 * unreachable-code check, which is about the mod's calls through the game's addresses. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <x86intrin.h>
#include <emmintrin.h>
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

#define VERSION "0.15.1"

#define LIMIT_WAIT    0x0040478Bu   /* mov edi,[GetTickCount] ... the wait and the step count */
#define LIMIT_AFTER   0x004047C0u   /* cmp eax,0x14: the game clamps and runs eax logic steps from here */
#define STEPS_VAR     0x004A00B4u   /* steps of this frame */
#define TICK_NOW      0x00770160u   /* GetTickCount of this frame */
#define TICK_LAST     0x006991ECu   /* GetTickCount of the previous frame */

static char g_ini[MAX_PATH], g_logpath[MAX_PATH];
static volatile int g_rate = 60;
static LARGE_INTEGER g_freq;
static unsigned int g_frame = 2;    /* counts frames: the age of the recorded depths */

static void Log(const char *fmt, ...)
{
    FILE *f = fopen(g_logpath, "a");
    va_list ap;
    if (!f) return;
    va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

/* TEMP lines are kept in memory and written once a second (from Timing), so that logging does not stall frames. */
#define TLOG_SIZE     (1 << 18)
static char g_tlog[TLOG_SIZE];
static unsigned int g_tlen;
static int g_tbuffered;             /* Timing runs, so the buffer gets written */

static void TFlush(void)
{
    FILE *f;
    if (!g_tlen) return;
    f = fopen(g_logpath, "a");
    if (f) {
        fwrite(g_tlog, 1, g_tlen, f);
        fclose(f);
    }
    g_tlen = 0;
}

static void TLog(const char *fmt, ...)
{
    va_list ap;
    int n;
    if (g_tlen + 2048 > TLOG_SIZE)
        TFlush();
    va_start(ap, fmt); n = vsnprintf(g_tlog + g_tlen, TLOG_SIZE - g_tlen - 1, fmt, ap); va_end(ap);
    if (n < 0) return;
    g_tlen += (unsigned int)n < TLOG_SIZE - g_tlen - 2 ? (unsigned int)n : TLOG_SIZE - g_tlen - 2;
    g_tlog[g_tlen++] = '\n';
    if (!g_tbuffered)
        TFlush();
}

/* TEMP crash report: the first access violations (first chance), with the module, registers, field of view and the
 * stack's return addresses into bug.exe, r_3dfx2.dll and the mod. */
static int g_fov;
static unsigned int g_rt_head, g_rt_tail;
static int g_rt_sleeping, g_rt_waiting;
static DWORD g_rt_owner;
static const char *ModName(DWORD a, DWORD *base)
{
    static char n[MAX_PATH];
    HMODULE m = 0;
    *base = 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCSTR)(UINT_PTR)a, &m) || !m)
        return "?";
    *base = (DWORD)(UINT_PTR)m;
    GetModuleFileNameA(m, n, sizeof n);
    return strrchr(n, '\\') ? strrchr(n, '\\') + 1 : n;
}

static LONG CALLBACK CrashReport(EXCEPTION_POINTERS *e)
{
    static volatile LONG count;
    CONTEXT *c = e->ContextRecord;
    DWORD base, *sp, i, n = 0;
    const char *mod;
    if (e->ExceptionRecord->ExceptionCode == 0x406D1388u || InterlockedIncrement(&count) > 6)
        return EXCEPTION_CONTINUE_SEARCH;
    Log("TEMP exception %#lx at %#lx, flags %#lx, %lu parameters", (unsigned long)e->ExceptionRecord->ExceptionCode,
        (unsigned long)(UINT_PTR)e->ExceptionRecord->ExceptionAddress, (unsigned long)e->ExceptionRecord->ExceptionFlags,
        (unsigned long)e->ExceptionRecord->NumberParameters);
    mod = ModName(c->Eip, &base);
    TFlush();
    Log("TEMP crash: access violation (%s %#lx) at %#lx = %s+%#lx, thread %lu, field of view %d (0 = auto)",
        e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
        (unsigned long)e->ExceptionRecord->ExceptionInformation[1], (unsigned long)c->Eip, mod,
        (unsigned long)(c->Eip - base), GetCurrentThreadId(), g_fov);
    Log("  ring: head %u tail %u (%u queued), render thread waiting %d sleeping %d, owner thread %lu",
        g_rt_head, g_rt_tail, g_rt_head - g_rt_tail, g_rt_waiting, g_rt_sleeping, g_rt_owner);
    Log("  eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx",
        c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    sp = (DWORD *)(UINT_PTR)c->Esp;
    for (i = 0; i < 1024 && n < 40; i++) {
        DWORD v;
        if (IsBadReadPtr(sp + i, 4)) break;
        v = sp[i];
        if (i < 12 || (v >= 0x401000 && v < 0x4A0000) || ((mod = ModName(v, &base)) && base && v - base >= 0x1000 &&
                v - base < 0x400000)) {
            mod = ModName(v, &base);
            Log("  [esp+%#lx] %08lx %s+%#lx", (unsigned long)(i * 4), (unsigned long)v, mod, (unsigned long)(v - base));
            n++;
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* TEMP profiler (INI Profile = 1): the time the mod's work takes in each frame, in processor time stamps (read in a
 * few nanoseconds, integer only), turned into ms with QueryPerformanceCounter over the same frame. A line for each
 * frame longer than PROF_SLOW_MS, and one summary a second. Sections are inclusive: "walk" holds preclip, which holds
 * near, screen and own. The i* sections are the intermediate frame's parts (iproj and ipreclip: its share of proj and
 * preclip, inside isky/iworld/ifx and idraw). Profile = 2 also times every projection (proj, sub, record, iproj),
 * which by itself costs a millisecond or more per frame; with 1 those read 0. The g* sections are the game's part of a
 * step: ghead from the limiter's return to the scene building (its flip, the step's frame drawn, the logic), gbuild
 * the building, gtail from there to the limiter. */
#define PROF_SLOW_MS  17.5
enum { P_DRAW3D, P_WALK, P_PRECLIP, P_NEAR, P_SCREEN, P_OWN, P_FINISH, P_PROJ, P_RECORD, P_SUB, P_FINE, P_CAM, P_CARS,
       P_BATCH, P_ZPLAN, P_ZPASS, P_ZCLEAR, P_INTER, P_STATE, P_WAIT, P_SAVE, P_IFLIP, P_IRENDER, P_ISWAPIN, P_ISKY,
       P_IWORLD, P_IFX, P_IDRAW, P_I2D, P_IPRES, P_ISWAPOUT, P_IPROJ, P_IPRECLIP, P_GHEAD, P_GBUILD, P_GTAIL, P_SORT,
       /* render thread: recording and the two waits (game thread), its calls and swaps (render thread) */
       P_QREC, P_QSYNC, P_QFULL, P_QPACE, P_RRUN, P_RSWAP, P_N };
/* milliseconds taken from the performance counter (pacing, see FrameWait), printed after the sections */
enum { V_LAG, V_SLOT, V_IEST, V_MEST, V_GAP, V_QKB, V_QFRAMES, V_RGAP, V_N };
enum { C_POLYS, C_PROJ, C_NEAR, C_SCREEN, C_CELLS, C_ZDRAW, C_ZWRITE, C_ZSKIP, C_ZFLUSH, C_INTER, C_SKIP, C_LATE,
       C_LONG, C_GLDRAW, C_GLTEX, C_GLMODE, C_GLSTATE, C_TEXIN, C_QCALLS, C_QSYNC, C_QPACE, C_N };
static const char *const g_pname[P_N + V_N] = {"draw3d", "walk", "preclip", "near", "screen", "own", "finish", "proj",
                                         "record", "sub", "fine", "cam", "cars", "batch", "zplan", "zpass", "zclear",
                                         "inter", "state", "wait", "save", "iflip", "irender", "iswapin",
                                         "isky", "iworld", "ifx", "idraw", "i2d", "ipresent", "iswapout", "iproj",
                                         "ipreclip", "ghead",
                                         "gbuild", "gtail", "sort", "qrec", "qsync", "qfull", "qpace", "rrun", "rswap",
                                         "lag", "slot", "iest", "mest", "gap", "qkb", "qframes", "rgap"};
static const char *const g_cname[C_N] = {"polys", "proj", "near", "screen", "cells", "ztest", "zwrite", "zskip",
                                         "zflush", "extra", "skip", "late", "long",
                                         "gldraw", "gltex", "glmode", "glstate", "texin", "qcalls", "qsync",
                                         "qpaced"};
static int g_profile;
static unsigned long long g_pt[P_N];
static unsigned int g_pc[C_N];
static double g_pv[V_N];
static unsigned long long g_mark;   /* where the game's current section (g*) began */

static inline unsigned long long PStart(void) { return g_profile ? __rdtsc() : 0; }
static inline void PEnd(int id, unsigned long long since) { if (g_profile) g_pt[id] += __rdtsc() - since; }
static inline void PCount(int id) { if (g_profile) g_pc[id]++; }
/* per projection: Profile = 2 only */
static inline unsigned long long PStartFine(void) { return g_profile > 1 ? __rdtsc() : 0; }
static inline void PEndFine(int id, unsigned long long since) { if (g_profile > 1) g_pt[id] += __rdtsc() - since; }
/* one section ends and the next begins */
static inline void PLap(int id, unsigned long long *since)
{
    if (g_profile) {
        unsigned long long now = __rdtsc();
        g_pt[id] += now - *since;
        *since = now;
    }
}

/* TEMP spike sampler (INI Profile = 3, on top of Profile = 1): a watchdog thread stops the game's main thread about
 * every millisecond, takes EIP and a copy of its stack, lets it go and only then picks the return addresses out of the
 * copy (nothing that could need a lock the stopped thread holds is done while it is stopped). The samples of each step
 * are summed up when the step ends: a block of lines for every slow step (busy over SPIKE_BUSY_MS or no intermediate
 * frame), and every ten seconds and at exit where slow steps spend more time than normal ones. */
#define SPIKE_BUSY_MS   14.0
#define SPIKE_BLOCKS    600          /* slow steps written out one by one; the run totals go on after that */
#define SPIKE_RING      4096u
#define SPIKE_FRAMES    8
#define SPIKE_STACK     4096         /* dwords of stack searched */
#define SPIKE_STEP_MAX  256          /* samples of one step listed (a longer one is a stall) */
#define SPIKE_MODULES   256
#define SPIKE_TABLE     4096u        /* a power of two */
#define SPIKE_STACKS    2048u        /* a power of two */
#define SPIKE_INTER     0x80         /* phase flag: inside RenderBetween */

enum { PH_OTHER, PH_LIMIT, PH_DECIDE, PH_WAIT, PH_FLIP, PH_WALK, PH_PRECLIP, PH_BATCH, PH_ZPLAN, PH_ZPASS, PH_2D,
       PH_LOGIC, PH_SAVE, PH_SCENE, PH_TAIL, PH_SWAP, PH_PRESENT, PH_N };
static const char *const g_phname[PH_N] = {"other", "limiter", "decide", "wait", "flip", "draw-walk", "preclip",
                                          "batch", "zplan", "zpass", "2d", "logic+rest", "state-save", "scene",
                                          "tail", "state-swap", "present"};
static volatile int g_phase;         /* what the main thread is doing (PH_*) */
static volatile int g_in_between;    /* and whether it is for an intermediate frame */
static int g_hide_draw;              /* the step being run is not shown: its own lists are not drawn (FrameWait) */
static int g_hide_flip;              /* and the game's flip that follows this limiter call shows nothing */
static inline int Phase(int p) { int old = g_phase; g_phase = p; return old; }

typedef struct { unsigned int eip, ret[SPIKE_FRAMES]; unsigned char phase, n; } Sample;
typedef struct {
    unsigned int base, end, from[4], to[4];      /* the module and its executable sections */
    int ncode, own;
    volatile int live;
    char name[40];
} Module;
typedef struct { unsigned int key, n[2]; } Count;             /* n: normal steps, slow steps */
typedef struct { unsigned int key, n[2]; Sample s; } Stack;

static int g_sampling;
static HANDLE g_main_thread, g_sampler;
static volatile int g_sampler_stop;
static unsigned int g_stack_base, g_stack_low, g_self_base;
static Sample g_ring[SPIKE_RING];
static volatile unsigned int g_ring_head, g_ring_tail, g_ring_dropped;
static Module g_mod[SPIKE_MODULES];
static volatile int g_nmod;
static int g_step_race, g_step_skipped;          /* of the step being run, set by FrameWait */
static Count g_leaf[SPIKE_TABLE], g_game[SPIKE_TABLE], g_incl[SPIKE_TABLE];
static Stack g_stacks[SPIKE_STACKS];
static unsigned int g_run_steps[2], g_run_samples[2], g_run_phase[2][2 * SPIKE_INTER];
static double g_run_ms[2], g_run_busy[2];

static void ModuleAdd(const MODULEENTRY32 *e)
{
    unsigned int base = (unsigned int)(UINT_PTR)e->modBaseAddr;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)e->modBaseAddr;
    const IMAGE_NT_HEADERS *nt;
    const IMAGE_SECTION_HEADER *sec;
    Module *m;
    int i;
    for (i = 0; i < g_nmod; i++)
        if (g_mod[i].base == base && !lstrcmpiA(g_mod[i].name, e->szModule)) {
            g_mod[i].live = 2;           /* still there */
            return;
        }
    if (g_nmod >= SPIKE_MODULES || dos->e_magic != IMAGE_DOS_SIGNATURE)
        return;
    nt = (const IMAGE_NT_HEADERS *)(e->modBaseAddr + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return;
    m = &g_mod[g_nmod];
    m->base = base;
    m->end = base + e->modBaseSize;
    m->ncode = 0;
    sec = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections && m->ncode < 4; i++)
        if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            unsigned int size = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
            m->from[m->ncode] = base + sec[i].VirtualAddress;
            m->to[m->ncode] = base + sec[i].VirtualAddress + size;
            m->ncode++;
        }
    snprintf(m->name, sizeof m->name, "%.39s", e->szModule);
    m->own = base == g_self_base || !lstrcmpiA(m->name, "bug.exe") || !lstrcmpiA(m->name, "r_3dfx2.dll") ||
             !lstrcmpiA(m->name, "glide2x.dll");
    m->live = 2;
    __asm__ __volatile__("" ::: "memory");
    g_nmod++;
}

static void ModulesRead(void)
{
    MODULEENTRY32 e;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    int i, ok;
    if (snap == INVALID_HANDLE_VALUE)
        return;
    for (i = 0; i < g_nmod; i++)
        if (g_mod[i].live) g_mod[i].live = 1;
    e.dwSize = sizeof e;
    for (ok = Module32First(snap, &e); ok; ok = Module32Next(snap, &e))
        ModuleAdd(&e);
    for (i = 0; i < g_nmod; i++)
        if (g_mod[i].live == 1) g_mod[i].live = 0;
    CloseHandle(snap);
}

static const Module *ModuleOf(unsigned int a)
{
    int i, n = g_nmod;
    for (i = 0; i < n; i++)
        if (g_mod[i].live && a >= g_mod[i].base && a < g_mod[i].end)
            return &g_mod[i];
    return NULL;
}

/* The module a stack word returns into, if it is a return address: in its code, just after a call instruction. */
static const Module *Return(unsigned int a)
{
    const Module *m;
    const unsigned char *p = (const unsigned char *)(UINT_PTR)a;
    int i;
    if (a < 0x10000u || !(m = ModuleOf(a)))
        return NULL;
    for (i = 0; i < m->ncode; i++)
        if (a >= m->from[i] + 7 && a <= m->to[i])
            break;
    if (i == m->ncode)
        return NULL;
    if (p[-5] == 0xE8 ||                                                             /* call rel32 */
        (p[-6] == 0xFF && (p[-5] == 0x15 || ((p[-5] & 0xF8) == 0x90 && p[-5] != 0x94))) ||   /* [mem], [reg+d32] */
        (p[-2] == 0xFF && ((p[-1] & 0xF8) == 0xD0 || ((p[-1] & 0xF8) == 0x10 && p[-1] != 0x14 && p[-1] != 0x15))) ||
        (p[-3] == 0xFF && (((p[-2] & 0xF8) == 0x50 && p[-2] != 0x54) || p[-2] == 0x14)) ||
        (p[-4] == 0xFF && p[-3] == 0x54) || (p[-7] == 0xFF && (p[-6] == 0x94 || p[-6] == 0x14)))
        return m;
    return NULL;
}

static DWORD WINAPI SpikeWatch(LPVOID unused)
{
    static unsigned int stack[SPIKE_STACK];
    DWORD read = 0;
    (void)unused;
    while (!g_sampler_stop) {
        CONTEXT c;
        Sample *s;
        const Module *m, *last = NULL;
        unsigned int eip = 0, words = 0, i, run = 0;
        int phase = 0, got = 0;
        Sleep(1);
        if (!read || GetTickCount() - read >= 5000) {
            ModulesRead();
            read = GetTickCount();
        }
        if (g_ring_head - g_ring_tail >= SPIKE_RING) {
            g_ring_dropped++;
            continue;
        }
        c.ContextFlags = CONTEXT_CONTROL;
        if (SuspendThread(g_main_thread) == (DWORD)-1)
            continue;
        /* the main thread is stopped: no allocations, no Log, no loader calls until it runs again */
        if (GetThreadContext(g_main_thread, &c)) {
            got = 1;
            eip = c.Eip;
            phase = g_phase | (g_in_between ? SPIKE_INTER : 0);
            if (c.Esp >= g_stack_low && c.Esp < g_stack_base) {
                words = (g_stack_base - c.Esp) / 4;
                if (words > SPIKE_STACK) words = SPIKE_STACK;
                memcpy(stack, (const void *)(UINT_PTR)c.Esp, words * 4);
            }
        }
        ResumeThread(g_main_thread);
        if (!got)
            continue;
        s = &g_ring[g_ring_head % SPIKE_RING];
        s->eip = eip;
        s->phase = (unsigned char)phase;
        s->n = 0;
        for (i = 0; i < words && s->n < SPIKE_FRAMES; i++) {
            if (!(m = Return(stack[i])))
                continue;
            run = m == last ? run + 1 : 0;
            last = m;
            if (!m->own && run >= 2)     /* two frames of a system module are enough: keep room for the game's */
                continue;
            s->ret[s->n++] = stack[i];
        }
        __asm__ __volatile__("" ::: "memory");
        g_ring_head++;
    }
    return 0;
}

/* Called by the main thread (the first FrameWait). */
static void SpikeStart(void)
{
    static int done;
    if (done)
        return;
    done = 1;
    g_stack_base = __readfsdword(0x04);
    g_stack_low = __readfsdword(0xE0C);              /* the bottom of the stack's reservation */
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main_thread, 0, FALSE,
                         DUPLICATE_SAME_ACCESS) ||
        !(g_sampler = CreateThread(NULL, 0, SpikeWatch, NULL, 0, NULL))) {
        Log("TEMP sampler: could not start (error %lu)", GetLastError());
        return;
    }
    SetThreadPriority(g_sampler, THREAD_PRIORITY_HIGHEST);
    Log("TEMP sampler: sampling thread %lu", GetCurrentThreadId());
}

/* "module+offset" (bug.exe: its address), with the nearest export before it for system modules. */
static const char *Where(unsigned int a, char *out, int size)
{
    const Module *m = ModuleOf(a);
    const unsigned char *b;
    const IMAGE_NT_HEADERS *nt;
    const IMAGE_EXPORT_DIRECTORY *x;
    unsigned int rva, best = 0, i;
    const char *name = NULL;
    IMAGE_DATA_DIRECTORY dir;
    if (!m) {
        snprintf(out, size, "?:%08x", a);
        return out;
    }
    if (!lstrcmpiA(m->name, "bug.exe")) {
        snprintf(out, size, "bug.exe:%08x", a);
        return out;
    }
    rva = a - m->base;
    if (!m->own) {
        b = (const unsigned char *)(UINT_PTR)m->base;
        nt = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
        dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        if (dir.VirtualAddress && dir.Size) {
            x = (const IMAGE_EXPORT_DIRECTORY *)(b + dir.VirtualAddress);
            for (i = 0; i < x->NumberOfNames; i++) {
                unsigned int ord = ((const unsigned short *)(b + x->AddressOfNameOrdinals))[i];
                unsigned int at = ((const unsigned int *)(b + x->AddressOfFunctions))[ord];
                if (at <= rva && at > best) {
                    best = at;
                    name = (const char *)(b + ((const unsigned int *)(b + x->AddressOfNames))[i]);
                }
            }
        }
    }
    if (name && rva - best < 0x1000)
        snprintf(out, size, "%s+%x(%.40s+%x)", m->name, rva, name, rva - best);
    else
        snprintf(out, size, "%s+%x", m->name, rva);
    return out;
}

/* The innermost address of the game, its renderer, Glide or the mod: what led to where the thread is. */
static unsigned int GameFrame(const Sample *s)
{
    const Module *m = ModuleOf(s->eip);
    int i;
    if (m && m->own)
        return s->eip;
    for (i = 0; i < s->n; i++)
        if ((m = ModuleOf(s->ret[i])) && m->own)
            return s->ret[i];
    return 0;
}

static void CountAdd(Count *t, unsigned int key, int slow)
{
    unsigned int h = (key * 2654435761u) >> 20, i;
    if (!key)
        return;
    for (i = 0; i < 64; i++, h = (h + 1) & (SPIKE_TABLE - 1))
        if (!t[h].key || t[h].key == key) {
            t[h].key = key;
            t[h].n[slow]++;
            return;
        }
}

static void StackAdd(const Sample *s, int slow)
{
    unsigned int key = 2166136261u, h, i;
    key = (key ^ s->phase) * 16777619u;
    key = (key ^ (s->eip >> 6)) * 16777619u;
    for (i = 0; i < s->n && i < 5; i++)
        key = (key ^ s->ret[i]) * 16777619u;
    if (!key) key = 1;
    h = key & (SPIKE_STACKS - 1);
    for (i = 0; i < 64; i++, h = (h + 1) & (SPIKE_STACKS - 1))
        if (!g_stacks[h].key || g_stacks[h].key == key) {
            if (!g_stacks[h].key) {
                g_stacks[h].key = key;
                g_stacks[h].s = *s;
            }
            g_stacks[h].n[slow]++;
            return;
        }
}

static void StackText(const Sample *s, char *out, int size)
{
    char w[112];
    int at, i;
    at = snprintf(out, size, "[%s%s] %s", s->phase & SPIKE_INTER ? "i:" : "",
                  g_phname[s->phase & (SPIKE_INTER - 1)], Where(s->eip, w, sizeof w));
    for (i = 0; i < s->n && at < size; i++)
        at += snprintf(out + at, size - at, " < %s", Where(s->ret[i], w, sizeof w));
}

/* "what": the most frequent values of v (of n), as "12x where ; ..." */
static void TopText(unsigned int number, const char *what, const unsigned int *v, int n)
{
    char line[900], w[112];
    unsigned char used[SPIKE_STEP_MAX] = {0};
    int at = 0, k, i, j;
    line[0] = 0;
    for (k = 0; k < 6; k++) {
        int best = -1, most = 0;
        for (i = 0; i < n; i++) {
            int c = 0;
            if (used[i] || !v[i]) continue;
            for (j = i; j < n; j++)
                c += v[j] == v[i];
            if (c > most) { most = c; best = i; }
        }
        if (best < 0 || at >= (int)sizeof line)
            break;
        at += snprintf(line + at, sizeof line - at, " %dx %s;", most, Where(v[best], w, sizeof w));
        for (j = 0; j < n; j++)
            if (v[j] == v[best]) used[j] = 1;
    }
    TLog("TEMP spike %u %s:%s", number, what, line);
}

static void SpikeBlock(unsigned int number, unsigned int from, int n, double frame, double busy, int skipped)
{
    unsigned int leaf[SPIKE_STEP_MAX], game[SPIKE_STEP_MAX];
    unsigned char used[SPIKE_STEP_MAX] = {0};
    char line[1200];
    int i, j, k, at = 0, run = 0;
    if (n > SPIKE_STEP_MAX) n = SPIKE_STEP_MAX;
    TLog("TEMP spike %u t %lu busy %.2f frame %.2f intermediate %s samples %d", number, (unsigned long)GetTickCount(),
         busy, frame, skipped ? "SKIPPED" : "shown", n);
    line[0] = 0;
    for (i = 0; i < n && at < (int)sizeof line; i++) {
        int p = g_ring[(from + i) % SPIKE_RING].phase;
        run++;
        if (i + 1 < n && g_ring[(from + i + 1) % SPIKE_RING].phase == p)
            continue;
        at += snprintf(line + at, sizeof line - at, " %s%s*%d", p & SPIKE_INTER ? "i:" : "",
                       g_phname[p & (SPIKE_INTER - 1)], run);
        run = 0;
    }
    TLog("TEMP spike %u timeline:%s", number, line);
    for (i = 0; i < n; i++) {
        const Sample *s = &g_ring[(from + i) % SPIKE_RING];
        int idle = (s->phase & (SPIKE_INTER - 1)) == PH_WAIT;
        leaf[i] = idle ? 0 : s->eip;
        game[i] = idle ? 0 : GameFrame(s);
        used[i] = (unsigned char)idle;
    }
    TopText(number, "at", leaf, n);
    TopText(number, "game/mod", game, n);
    for (k = 0; k < 3; k++) {
        int best = -1, most = 0;
        const Sample *a, *b;
        for (i = 0; i < n; i++) {
            int c = 0;
            if (used[i]) continue;
            a = &g_ring[(from + i) % SPIKE_RING];
            for (j = i; j < n; j++) {
                b = &g_ring[(from + j) % SPIKE_RING];
                c += !used[j] && b->phase == a->phase && GameFrame(b) == GameFrame(a);
            }
            if (c > most) { most = c; best = i; }
        }
        if (best < 0)
            break;
        a = &g_ring[(from + best) % SPIKE_RING];
        StackText(a, line, sizeof line);
        TLog("TEMP spike %u stack %dx %s", number, most, line);
        for (j = n - 1; j >= 0; j--) {
            b = &g_ring[(from + j) % SPIKE_RING];
            if (b->phase == a->phase && GameFrame(b) == GameFrame(a)) used[j] = 1;
        }
    }
}

/* ms per step of "count" samples of the slow or the normal steps */
static double PerStep(unsigned int count, int slow)
{
    if (!g_run_samples[slow] || !g_run_steps[slow])
        return 0.0;
    return (double)count / g_run_samples[slow] * g_run_ms[slow] / g_run_steps[slow];
}

static double Excess(const unsigned int *n) { return PerStep(n[1], 1) - PerStep(n[0], 0); }

/* The entries of a table (of Count or Stack: key, n[2] first) where slow steps spend the most over normal ones. */
static int Worst(const void *table, unsigned int size, int stride, const Count **best, int want)
{
    int n = 0, j;
    unsigned int i;
    for (i = 0; i < size; i++) {
        const Count *c = (const Count *)((const char *)table + i * stride);
        if (!c->key || (n == want && Excess(c->n) <= Excess(best[n - 1]->n)))
            continue;
        if (n < want) n++;
        for (j = n - 1; j > 0 && Excess(best[j - 1]->n) < Excess(c->n); j--)
            best[j] = best[j - 1];
        best[j] = c;
    }
    return n;
}

static void RunTable(const char *what, const Count *table, int want)
{
    const Count *best[20];
    char w[112];
    int i, n = Worst(table, SPIKE_TABLE, sizeof *table, best, want);
    for (i = 0; i < n; i++)
        TLog("TEMP run %s %+.3f ms/step (slow %.3f normal %.3f) %s", what, Excess(best[i]->n), PerStep(best[i]->n[1], 1),
             PerStep(best[i]->n[0], 0), Where(best[i]->key, w, sizeof w));
}

static void SpikeRun(void)
{
    const Count *best[8];
    char line[1200];
    unsigned char used[2 * SPIKE_INTER] = {0};
    unsigned int samples = g_run_samples[0] + g_run_samples[1];
    int i, k, n;
    if (!samples)
        return;
    TLog("TEMP run t %lu steps slow %u (frame %.2f busy %.2f) normal %u (frame %.2f busy %.2f), a sample every %.2f ms, "
         "%u dropped", (unsigned long)GetTickCount(), g_run_steps[1],
         g_run_steps[1] ? g_run_ms[1] / g_run_steps[1] : 0.0, g_run_steps[1] ? g_run_busy[1] / g_run_steps[1] : 0.0,
         g_run_steps[0], g_run_steps[0] ? g_run_ms[0] / g_run_steps[0] : 0.0,
         g_run_steps[0] ? g_run_busy[0] / g_run_steps[0] : 0.0, (g_run_ms[0] + g_run_ms[1]) / samples,
         g_ring_dropped);
    for (k = 0; k < 2 * SPIKE_INTER; k++) {
        int top = -1;
        double most = 0.0;
        for (i = 0; i < 2 * SPIKE_INTER; i++) {
            unsigned int c[2] = {g_run_phase[0][i], g_run_phase[1][i]};
            if (!used[i] && (c[0] || c[1]) && (top < 0 || Excess(c) > most)) {
                most = Excess(c);
                top = i;
            }
        }
        if (top < 0)
            break;
        used[top] = 1;
        TLog("TEMP run phase %+.3f ms/step (slow %.3f normal %.3f) %s%s", most, PerStep(g_run_phase[1][top], 1),
             PerStep(g_run_phase[0][top], 0), top & SPIKE_INTER ? "i:" : "", g_phname[top & (SPIKE_INTER - 1)]);
    }
    RunTable("at", g_leaf, 15);              /* 64-byte pieces of code, waits left out */
    RunTable("game/mod", g_game, 15);        /* the innermost 64 bytes of the game or the mod */
    RunTable("caller", g_incl, 20);          /* return addresses anywhere on the stack */
    n = Worst(g_stacks, SPIKE_STACKS, sizeof g_stacks[0], best, 8);
    for (i = 0; i < n; i++) {
        const Stack *s = (const Stack *)best[i];
        StackText(&s->s, line, sizeof line);
        TLog("TEMP run stack %+.3f ms/step (slow %.3f normal %.3f) %s", Excess(s->n), PerStep(s->n[1], 1),
             PerStep(s->n[0], 0), line);
    }
}

/* The step is over: sum up the samples taken during it. */
static void SpikeStep(double frame, double busy)
{
    static unsigned int blocks;
    static DWORD reported;
    unsigned int from = g_ring_tail, to = g_ring_head, at;
    int race = g_step_race, skipped = g_step_skipped, slow = busy > SPIKE_BUSY_MS || skipped, i, j;
    __asm__ __volatile__("" ::: "memory");
    g_step_race = g_step_skipped = 0;
    if (race && frame < 250.0) {
        g_run_steps[slow]++;
        g_run_ms[slow] += frame;
        g_run_busy[slow] += busy;
        for (at = from; at != to; at++) {
            const Sample *s = &g_ring[at % SPIKE_RING];
            g_run_samples[slow]++;
            g_run_phase[slow][s->phase]++;
            if ((s->phase & (SPIKE_INTER - 1)) == PH_WAIT)
                continue;
            CountAdd(g_leaf, s->eip & ~63u, slow);
            CountAdd(g_game, GameFrame(s) & ~63u, slow);
            for (i = 0; i < s->n; i++) {
                for (j = 0; j < i && s->ret[j] != s->ret[i]; j++)
                    ;
                if (j == i)
                    CountAdd(g_incl, s->ret[i], slow);
            }
            StackAdd(s, slow);
        }
        if (slow && to != from && blocks < SPIKE_BLOCKS)
            SpikeBlock(++blocks, from, (int)(to - from), frame, busy, skipped);
    }
    __asm__ __volatile__("" ::: "memory");
    g_ring_tail = to;
    if (!reported)
        reported = GetTickCount();
    else if (GetTickCount() - reported >= 10000) {
        reported = GetTickCount();
        SpikeRun();
    }
}

static void SpikeStop(void)
{
    if (!g_sampler)
        return;
    g_sampler_stop = 1;
    WaitForSingleObject(g_sampler, 200);
    g_sampler = NULL;
    SpikeRun();
}

/* Render thread (INI RenderThread, see the top). */
#define RT_RING       (16u << 20)          /* a power of two; a race frame takes about 1 MB */
#define RT_MAXDATA    (RT_RING / 4)
#define RT_STALL_MS   5000
#define RT_PENDING_AT 0xD064u              /* r_3dfx2.dll: grBufferNumPending's pointer */
#define RT_RESOLVED   0xD218u              /* not 0: it has looked its Glide pointers up */
#define RT_RESOLVE    0x5410u              /* the lookup, run again by fxGlideShutdown ... */
#define RT_RESOLVE_AT 0x60A0u              /* ... here, before its jump to grGlideShutdown */
#define RT_VERTEX     0x3Cu                /* GrVertex */

enum { RTK_CALL, RTK_SWAP, RTK_WRAP };

typedef struct {                           /* followed by the arguments and then the data they point to */
    unsigned int size;                     /* of the whole record, a multiple of 16 */
    void *fn;
    unsigned int *result;                  /* where the answer goes, or NULL */
    unsigned short nargs, kind;
    unsigned int arg[];
} RtCmd;

/* id, pointer's offset in r_3dfx2.dll, decorated name in glide2x.dll, arguments: handled by a plain proxy */
#define RT_PLAIN(X) \
    X(ALPHABLEND, 0xD04C, "_grAlphaBlendFunction@16", 4) X(ALPHACOMBINE, 0xD050, "_grAlphaCombine@20", 5) \
    X(ALPHATEST, 0xD058, "_grAlphaTestFunction@4", 1) X(ALPHAREF, 0xD05C, "_grAlphaTestReferenceValue@4", 1) \
    X(CLEAR, 0xD060, "_grBufferClear@12", 3) X(CHROMAMODE, 0xD070, "_grChromakeyMode@4", 1) \
    X(CHROMAVALUE, 0xD074, "_grChromakeyValue@4", 1) X(COLORCOMBINE, 0xD07C, "_grColorCombine@20", 5) \
    X(COLORMASK, 0xD080, "_grColorMask@8", 2) X(CONSTANT, 0xD084, "_grConstantColorValue@4", 1) \
    X(CULL, 0xD08C, "_grCullMode@4", 1) X(DEPTHFUNC, 0xD094, "_grDepthBufferFunction@4", 1) \
    X(DEPTHMODE, 0xD098, "_grDepthBufferMode@4", 1) X(DEPTHMASK, 0xD09C, "_grDepthMask@4", 1) \
    X(GAMMA, 0xD0D4, "_grGammaCorrectionValue@4", 1) X(RENDERBUFFER, 0xD114, "_grRenderBuffer@4", 1) \
    X(CLAMPMODE, 0xD164, "_grTexClampMode@12", 3) X(TEXCOMBINE, 0xD168, "_grTexCombine@28", 7) \
    X(FILTER, 0xD188, "_grTexFilterMode@12", 3)
/* with a proxy of their own */
#define RT_OTHER(X) \
    X(PENDING, RT_PENDING_AT, "_grBufferNumPending@0", 0) X(SWAP, 0xD068, "_grBufferSwap@4", 1) \
    X(LINE, 0xD0A8, "_grDrawLine@8", 2) X(POLYGON, 0xD0B8, "_grDrawPolygon@12", 3) \
    X(VLIST, 0xD0BC, "_grDrawPolygonVertexList@8", 2) X(TRIANGLE, 0xD0C0, "_grDrawTriangle@12", 3) \
    X(GETSTATE, 0xD0D8, "_grGlideGetState@4", 1) X(INIT, 0xD0E0, "_grGlideInit@0", 0) \
    X(SETSTATE, 0xD0E4, "_grGlideSetState@4", 1) X(SHUTDOWN, 0xD0EC, "_grGlideShutdown@0", 0) \
    X(LFBWRITE, 0xD110, "_grLfbWriteRegion@32", 8) X(SSTCONTROL, 0xD120, "_grSstControl@4", 1) \
    X(BOARDS, 0xD134, "_grSstQueryBoards@4", 1) X(HARDWARE, 0xD138, "_grSstQueryHardware@4", 1) \
    X(HEIGHT, 0xD140, "_grSstScreenHeight@0", 0) X(WIDTH, 0xD144, "_grSstScreenWidth@0", 0) \
    X(SELECT, 0xD148, "_grSstSelect@4", 1) X(WINCLOSE, 0xD158, "_grSstWinClose@0", 0) \
    X(WINOPEN, 0xD15C, "_grSstWinOpen@28", 7) X(DOWNLOAD, 0xD178, "_grTexDownloadMipMapLevel@32", 8) \
    X(MAXADDR, 0xD190, "_grTexMaxAddress@4", 1) X(MINADDR, 0xD194, "_grTexMinAddress@4", 1) \
    X(TEXSOURCE, 0xD1A8, "_grTexSource@16", 4) X(MEMREQUIRED, 0xD1AC, "_grTexTextureMemRequired@8", 2)
#define RT_ENUM(id, at, name, n) RT_##id,
enum { RT_PLAIN(RT_ENUM) RT_OTHER(RT_ENUM) RT_N };
#define RT_SLOT(id, at, name, n) { at, name },
static const struct { unsigned int at; const char *name; } g_rt_slot[RT_N] = { RT_PLAIN(RT_SLOT) RT_OTHER(RT_SLOT) };

static int g_rt_mode;                      /* INI RenderThread */
static int g_rt_paces;                     /* the render thread holds each swap until its display time */
static LONGLONG g_swap_due;                /* display time of the next swap (performance counter), 0: at once */
static LONGLONG g_paced;                   /* the game thread's waits in swaps that were pacing, not work */
static void *g_rt_real[RT_N];              /* glide2x.dll's functions */
static unsigned char *g_rt_ring, *g_rt_r3;
/* g_rt_head, g_rt_tail (above): bytes written and replayed, modulo 2^32 */
static int g_rt_quit;
static HANDLE g_rt_thread, g_rt_wake, g_rt_done;
/* g_rt_owner (above): the game's thread, the only one that records */
static int g_rt_inside;                    /* check mode: a record is being made into its call */
static unsigned int g_rt_sent, g_rt_shown;     /* swaps recorded and made */
static unsigned short g_rt_cw;
static unsigned int g_rt_mxcsr;
static unsigned long long g_rt_began;      /* profiler: the record being written */
/* profiler, written by the render thread: its time in calls and in swaps (time stamp counter / 16, wrapping), and the
 * longest time between two of its swaps in performance counts */
static volatile unsigned int g_rt_run, g_rt_swaptime, g_rt_gap;
static unsigned int g_rt_screen[2], g_rt_texmin[2], g_rt_texmax[2], g_rt_known;    /* answers that do not change */

static unsigned int __attribute__((force_align_arg_pointer)) RtInvoke(void *fn, const unsigned int *a, unsigned int n)
{
    typedef unsigned int U;
    switch (n) {
    case 0: return ((U (__stdcall *)(void))fn)();
    case 1: return ((U (__stdcall *)(U))fn)(a[0]);
    case 2: return ((U (__stdcall *)(U, U))fn)(a[0], a[1]);
    case 3: return ((U (__stdcall *)(U, U, U))fn)(a[0], a[1], a[2]);
    case 4: return ((U (__stdcall *)(U, U, U, U))fn)(a[0], a[1], a[2], a[3]);
    case 5: return ((U (__stdcall *)(U, U, U, U, U))fn)(a[0], a[1], a[2], a[3], a[4]);
    case 7: return ((U (__stdcall *)(U, U, U, U, U, U, U))fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    case 8: return ((U (__stdcall *)(U, U, U, U, U, U, U, U))fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    }
    return 0;
}

/* The data of a record: after its arguments. */
static inline unsigned char *RtData(RtCmd *c) { return (unsigned char *)(c->arg + c->nargs); }

static unsigned long long g_rt_held;      /* the render thread's waits for display times: not work (profiler) */

/* The render thread waits for a swap's display time. One more than 50 ms away is not waited for. */
static void RtHold(LONGLONG due)
{
    LARGE_INTEGER now;
    unsigned long long began = __rdtsc();
    QueryPerformanceCounter(&now);
    if (due - now.QuadPart > g_freq.QuadPart / 20)
        return;
    while (now.QuadPart < due) {
        if (due - now.QuadPart > g_freq.QuadPart / 500)   /* more than 2 ms to go: give the CPU away */
            Sleep(1);
        else
            _mm_pause();
        QueryPerformanceCounter(&now);
    }
    g_rt_held += __rdtsc() - began;
}

/* The record at the tail, and the tail past it. */
static void RtStep(void)
{
    unsigned int tail = g_rt_tail;
    RtCmd *c = (RtCmd *)(g_rt_ring + tail % RT_RING);
    unsigned int size = c->size;
    if (c->kind == RTK_CALL) {
        unsigned int r = RtInvoke(c->fn, c->arg, c->nargs);
        if (c->result)
            *c->result = r;
    } else if (c->kind == RTK_SWAP) {
        static LONGLONG last;
        unsigned long long began;
        LARGE_INTEGER now;
        LONGLONG due;
        memcpy(&due, RtData(c), sizeof due);
        if (due)
            RtHold(due);
        began = __rdtsc();
        while ((int)RtInvoke(g_rt_real[RT_PENDING], NULL, 0) > 0)       /* as the renderer's Flip does */
            _mm_pause();
        RtInvoke(c->fn, c->arg, c->nargs);
        g_rt_swaptime += (unsigned int)((__rdtsc() - began) >> 4);
        QueryPerformanceCounter(&now);
        if (last && now.QuadPart - last > (LONGLONG)g_rt_gap)
            g_rt_gap = (unsigned int)(now.QuadPart - last);
        last = now.QuadPart;
        __atomic_store_n(&g_rt_shown, g_rt_shown + 1, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&g_rt_tail, tail + size, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&g_rt_waiting, __ATOMIC_SEQ_CST))
        SetEvent(g_rt_done);
}

static DWORD WINAPI __attribute__((force_align_arg_pointer)) RtThread(void *unused)
{
    (void)unused;
    __asm__ volatile("fldcw %0" : : "m"(g_rt_cw));         /* round as the game's thread does */
    __asm__ volatile("ldmxcsr %0" : : "m"(g_rt_mxcsr));
    for (;;) {
        unsigned long long began;
        if (__atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE) == g_rt_tail) {
            unsigned long long since = __rdtsc();
            while (__atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE) == g_rt_tail && __rdtsc() - since < 400000)
                _mm_pause();                               /* about 0.1 ms: the next call is usually near */
            if (__atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE) == g_rt_tail) {
                __atomic_store_n(&g_rt_sleeping, 1, __ATOMIC_SEQ_CST);
                if (__atomic_load_n(&g_rt_head, __ATOMIC_SEQ_CST) == g_rt_tail &&
                    !__atomic_load_n(&g_rt_quit, __ATOMIC_SEQ_CST))
                    WaitForSingleObject(g_rt_wake, INFINITE);
                __atomic_store_n(&g_rt_sleeping, 0, __ATOMIC_SEQ_CST);
                if (__atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE) == g_rt_tail) {
                    if (__atomic_load_n(&g_rt_quit, __ATOMIC_ACQUIRE))
                        return 0;
                    continue;
                }
            }
        }
        began = __rdtsc();
        while (__atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE) != g_rt_tail) {
            unsigned int shown = g_rt_shown;
            RtStep();
            if (g_rt_shown != shown)
                break;                                     /* so that the time is added up every frame */
        }
        g_rt_run += (unsigned int)((__rdtsc() - began - g_rt_held) >> 4);
        g_rt_held = 0;
    }
}

/* One turn of a wait of the game's thread for the render thread. Messages other threads send to the game's window
 * (the display side may, while it shows a frame) are let through; posted ones stay for the game's own loop. A window
 * procedure run here may call Glide: every wait is where no record is half written. Should it then wait for the very
 * thread that sent the message, that thread is answered after half a second, so that the two cannot lock up. */
static void RtWait(unsigned int *turns, DWORD *since)
{
    static int told;
    MSG m;
    if (++*turns < 2000) {
        _mm_pause();
        return;
    }
    if (*turns == 2000)
        *since = GetTickCount();
    else {
        DWORD waited = GetTickCount() - *since;
        if (waited > 500 && InSendMessage())
            ReplyMessage(0);
        if (!told && waited > RT_STALL_MS) {
            told = 1;
            Log("Render thread: no progress for %d s", RT_STALL_MS / 1000);
        }
    }
    __atomic_store_n(&g_rt_waiting, 1, __ATOMIC_SEQ_CST);
    MsgWaitForMultipleObjects(1, &g_rt_done, FALSE, 1, QS_SENDMESSAGE);
    __atomic_store_n(&g_rt_waiting, 0, __ATOMIC_SEQ_CST);
    PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
}

/* Wait until the render thread has replayed up to "pos". */
static void RtUntil(unsigned int pos, int section)
{
    unsigned long long began;
    unsigned int turns = 0;
    DWORD since = 0;
    if ((int)(__atomic_load_n(&g_rt_tail, __ATOMIC_ACQUIRE) - pos) >= 0)
        return;
    began = PStart();
    while ((int)(__atomic_load_n(&g_rt_tail, __ATOMIC_ACQUIRE) - pos) < 0)
        RtWait(&turns, &since);
    PEnd(section, began);
}

static void RtDrain(void)
{
    if (g_rt_thread)
        RtUntil(g_rt_head, P_QSYNC);
}

/* Glide calls from another thread (none are expected) wait for the queue and are made where they are; so are, in
 * check mode, calls made while one is being made (by a window procedure). */
static inline int RtForeign(void)
{
    static int told;
    if (g_rt_inside)
        return 1;
    if (GetCurrentThreadId() == g_rt_owner)
        return 0;
    if (!told) {
        told = 1;
        Log("Render thread: a Glide call from another thread, made there");
    }
    while (__atomic_load_n(&g_rt_tail, __ATOMIC_ACQUIRE) != __atomic_load_n(&g_rt_head, __ATOMIC_ACQUIRE))
        Sleep(0);
    return 1;
}

static void RtPublish(unsigned int head)
{
    __atomic_store_n(&g_rt_head, head, __ATOMIC_SEQ_CST);
    if (g_rt_mode == 2 && __atomic_load_n(&g_rt_sleeping, __ATOMIC_SEQ_CST))
        SetEvent(g_rt_wake);
}

/* Room for a record with "nargs" arguments and "data" bytes after them, waiting while the ring is full. */
static RtCmd *RtBegin(void *fn, int kind, unsigned int nargs, unsigned int data)
{
    unsigned int size = (sizeof(RtCmd) + nargs * 4 + data + 15) & ~15u, turns = 0;
    DWORD since = 0;
    for (;;) {
        unsigned int head = g_rt_head, at = head % RT_RING, skip = at + size > RT_RING ? RT_RING - at : 0;
        if (head + skip + size - __atomic_load_n(&g_rt_tail, __ATOMIC_ACQUIRE) <= RT_RING) {
            RtCmd *c = (RtCmd *)(g_rt_ring + at);
            if (skip) {                                    /* a record does not wrap: skip to the start */
                c->size = skip;
                c->kind = RTK_WRAP;
                RtPublish(head + skip);
                if (g_rt_mode == 1)
                    RtStep();
                continue;
            }
            g_rt_began = PStart();
            c->size = size;
            c->fn = fn;
            c->result = NULL;
            c->nargs = (unsigned short)nargs;
            c->kind = (unsigned short)kind;
            return c;
        }
        {
            unsigned long long began = PStart();
            RtWait(&turns, &since);
            PEnd(P_QFULL, began);
        }
    }
}

static void RtCommit(const RtCmd *c)
{
    PCount(C_QCALLS);
    PEnd(P_QREC, g_rt_began);
    RtPublish(g_rt_head + c->size);
    if (g_rt_mode == 1) {
        g_rt_inside = 1;
        RtStep();
        g_rt_inside = 0;
    }
}

static void RtCall(int id, const unsigned int *a, unsigned int n)
{
    RtCmd *c;
    if (RtForeign()) {
        RtInvoke(g_rt_real[id], a, n);
        return;
    }
    c = RtBegin(g_rt_real[id], RTK_CALL, n, 0);
    memcpy(c->arg, a, n * 4);
    RtCommit(c);
}

/* A call that answers, or whose pointers are the caller's own: queued, and waited for. */
static unsigned int RtSync(int id, const unsigned int *a, unsigned int n)
{
    unsigned int result = 0;
    RtCmd *c;
    if (RtForeign())
        return RtInvoke(g_rt_real[id], a, n);
    c = RtBegin(g_rt_real[id], RTK_CALL, n, 0);
    memcpy(c->arg, a, n * 4);
    c->result = &result;
    PCount(C_QSYNC);
    RtCommit(c);
    RtUntil(g_rt_head, P_QSYNC);
    return result;
}

/* A call that stays on the game's thread, with the queue empty. */
static unsigned int RtDirect(int id, const unsigned int *a, unsigned int n)
{
    if (!RtForeign())
        RtDrain();
    return RtInvoke(g_rt_real[id], a, n);
}

#define RT_PROXY static __stdcall __attribute__((force_align_arg_pointer))
#define U unsigned int
#define RT_ARGS1 U a
#define RT_ARGS2 U a, U b
#define RT_ARGS3 U a, U b, U c
#define RT_ARGS4 U a, U b, U c, U d
#define RT_ARGS5 U a, U b, U c, U d, U e
#define RT_ARGS7 U a, U b, U c, U d, U e, U f, U g
#define RT_LIST1 a
#define RT_LIST2 a, b
#define RT_LIST3 a, b, c
#define RT_LIST4 a, b, c, d
#define RT_LIST5 a, b, c, d, e
#define RT_LIST7 a, b, c, d, e, f, g
#define RT_DEFINE(id, at, name, n) \
    RT_PROXY void Rt_##id(RT_ARGS##n) { U v[n] = {RT_LIST##n}; RtCall(RT_##id, v, n); }
RT_PLAIN(RT_DEFINE)

RT_PROXY U Rt_PENDING(void) { return 0; }        /* the queued swap waits for the real count */

RT_PROXY void Rt_SWAP(U interval)
{
    unsigned long long began;
    unsigned int turns = 0, depth, frames;
    DWORD since = 0;
    RtCmd *c;
    static LONGLONG dues[8];
    LONGLONG due = g_rt_paces ? g_swap_due : 0, held;
    LARGE_INTEGER start, end;
    unsigned int ahead = due ? 2 : 1;
    g_swap_due = 0;
    if (RtForeign()) {
        RtInvoke(g_rt_real[RT_SWAP], &interval, 1);
        return;
    }
    c = RtBegin(g_rt_real[RT_SWAP], RTK_SWAP, 1, sizeof due);
    c->arg[0] = interval;
    memcpy(RtData(c), &due, sizeof due);
    g_rt_sent++;
    dues[g_rt_sent & 7] = due;
    if (g_profile) {
        depth = g_rt_head + c->size - __atomic_load_n(&g_rt_tail, __ATOMIC_ACQUIRE);
        frames = g_rt_sent - __atomic_load_n(&g_rt_shown, __ATOMIC_ACQUIRE);
        if (depth / 1024.0 > g_pv[V_QKB]) g_pv[V_QKB] = depth / 1024.0;
        if (frames > g_pv[V_QFRAMES]) g_pv[V_QFRAMES] = frames;
    }
    RtCommit(c);
    /* back-pressure: at most one swap queued behind the frame now being recorded, two with display times (the
     * game's thread then has a whole frame spacing more for its own work) */
    if (g_rt_sent - __atomic_load_n(&g_rt_shown, __ATOMIC_ACQUIRE) <= ahead)
        return;
    PCount(C_QPACE);
    began = PStart();
    QueryPerformanceCounter(&start);
    while (g_rt_sent - __atomic_load_n(&g_rt_shown, __ATOMIC_ACQUIRE) > ahead)
        RtWait(&turns, &since);
    QueryPerformanceCounter(&end);
    held = dues[(g_rt_sent - ahead) & 7] - start.QuadPart;  /* the part until that swap's time is not work */
    if (held > end.QuadPart - start.QuadPart)
        held = end.QuadPart - start.QuadPart;
    if (held > 0)
        g_paced += held;
    PEnd(P_QPACE, began);
}

/* Vertices are copied when the call is made: the mod rewrites their depth afterwards. */
static void RtVertices(int id, const unsigned char *const *v, unsigned int n)
{
    unsigned int i, a[3];
    RtCmd *c;
    if (RtForeign()) {
        for (i = 0; i < n; i++)
            a[i] = (U)(UINT_PTR)v[i];
        RtInvoke(g_rt_real[id], a, n);
        return;
    }
    c = RtBegin(g_rt_real[id], RTK_CALL, n, n * RT_VERTEX);
    for (i = 0; i < n; i++) {
        unsigned char *to = RtData(c) + i * RT_VERTEX;
        memcpy(to, v[i], RT_VERTEX);
        c->arg[i] = (U)(UINT_PTR)to;
    }
    RtCommit(c);
}

RT_PROXY void Rt_LINE(const unsigned char *a, const unsigned char *b)
{
    const unsigned char *v[2] = {a, b};
    RtVertices(RT_LINE, v, 2);
}

RT_PROXY void Rt_TRIANGLE(const unsigned char *a, const unsigned char *b, const unsigned char *c)
{
    const unsigned char *v[3] = {a, b, c};
    RtVertices(RT_TRIANGLE, v, 3);
}

RT_PROXY void Rt_VLIST(U n, const unsigned char *v)
{
    U a[2] = {n, (U)(UINT_PTR)v};
    RtCmd *c;
    if (n > 64 || RtForeign()) {
        RtSync(RT_VLIST, a, 2);
        return;
    }
    c = RtBegin(g_rt_real[RT_VLIST], RTK_CALL, 2, n * RT_VERTEX);
    memcpy(RtData(c), v, n * RT_VERTEX);
    c->arg[0] = n;
    c->arg[1] = (U)(UINT_PTR)RtData(c);
    RtCommit(c);
}

/* grDrawPolygon(n, indices, vertices): only the vertices named are copied, in their order. */
RT_PROXY void Rt_POLYGON(U n, const int *index, const unsigned char *v)
{
    U a[3] = {n, (U)(UINT_PTR)index, (U)(UINT_PTR)v}, i;
    unsigned char *to;
    int *list;
    RtCmd *c;
    if (n > 64 || RtForeign()) {
        RtSync(RT_POLYGON, a, 3);
        return;
    }
    c = RtBegin(g_rt_real[RT_POLYGON], RTK_CALL, 3, n * (4 + RT_VERTEX));
    list = (int *)RtData(c);
    to = RtData(c) + n * 4;
    for (i = 0; i < n; i++) {
        list[i] = (int)i;
        memcpy(to + i * RT_VERTEX, v + index[i] * (int)RT_VERTEX, RT_VERTEX);
    }
    c->arg[0] = n;
    c->arg[1] = (U)(UINT_PTR)list;
    c->arg[2] = (U)(UINT_PTR)to;
    RtCommit(c);
}

RT_PROXY void Rt_TEXSOURCE(U tmu, U address, U evenodd, const unsigned int *info)
{
    U a[4] = {tmu, address, evenodd, (U)(UINT_PTR)info};
    RtCmd *c;
    if (RtForeign()) {
        RtInvoke(g_rt_real[RT_TEXSOURCE], a, 4);
        return;
    }
    c = RtBegin(g_rt_real[RT_TEXSOURCE], RTK_CALL, 4, 20);          /* GrTexInfo: 4 numbers and the data pointer */
    memcpy(RtData(c), info, 20);
    memcpy(c->arg, a, 12);
    c->arg[3] = (U)(UINT_PTR)RtData(c);
    RtCommit(c);
}

/* Bytes of one mip level: GR_LOD_256 (0) .. GR_LOD_1 (8), GR_ASPECT_8x1 (0) .. 1x1 (3) .. 1x8 (6); 0 if unknown. */
static unsigned int RtTexBytes(U lod, U aspect, U format)
{
    unsigned int w, h;
    if (lod > 8 || aspect > 6 || format > 14 || format == 6 || format == 7)
        return 0;
    w = h = 256u >> lod;
    if (aspect < 3) h >>= 3 - aspect;
    else w >>= aspect - 3;
    if (!w) w = 1;
    if (!h) h = 1;
    return w * h * (format >= 8 ? 2 : 1);
}

RT_PROXY void Rt_DOWNLOAD(U tmu, U start, U lod, U largest, U aspect, U format, U evenodd, const void *data)
{
    U a[8] = {tmu, start, lod, largest, aspect, format, evenodd, (U)(UINT_PTR)data};
    unsigned int bytes = RtTexBytes(lod, aspect, format);
    RtCmd *c;
    if (!bytes || bytes > RT_MAXDATA || !data || RtForeign()) {
        RtSync(RT_DOWNLOAD, a, 8);
        return;
    }
    c = RtBegin(g_rt_real[RT_DOWNLOAD], RTK_CALL, 8, bytes);
    memcpy(RtData(c), data, bytes);
    memcpy(c->arg, a, 28);
    c->arg[7] = (U)(UINT_PTR)RtData(c);
    RtCommit(c);
}

RT_PROXY void Rt_GETSTATE(U state) { RtSync(RT_GETSTATE, &state, 1); }
RT_PROXY void Rt_SETSTATE(U state) { RtSync(RT_SETSTATE, &state, 1); }
RT_PROXY U Rt_LFBWRITE(U buffer, U x, U y, U format, U w, U h, U stride, U data)
{
    U a[8] = {buffer, x, y, format, w, h, stride, data};
    return RtSync(RT_LFBWRITE, a, 8);
}

/* The window, the board and Glide itself: on the game's thread. */
RT_PROXY void Rt_INIT(void) { RtDirect(RT_INIT, NULL, 0); }
RT_PROXY void Rt_SHUTDOWN(void) { g_rt_known = 0; RtDirect(RT_SHUTDOWN, NULL, 0); }
RT_PROXY void Rt_SSTCONTROL(U code) { RtDirect(RT_SSTCONTROL, &code, 1); }
RT_PROXY U Rt_BOARDS(U out) { return RtDirect(RT_BOARDS, &out, 1); }
RT_PROXY U Rt_HARDWARE(U out) { return RtDirect(RT_HARDWARE, &out, 1); }
RT_PROXY void Rt_SELECT(U board) { RtDirect(RT_SELECT, &board, 1); }
RT_PROXY void Rt_WINCLOSE(void) { g_rt_known = 0; RtDirect(RT_WINCLOSE, NULL, 0); }
RT_PROXY U Rt_WINOPEN(U window, U res, U refresh, U format, U origin, U colors, U aux)
{
    U a[7] = {window, res, refresh, format, origin, colors, aux};
    g_rt_known = 0;
    return RtDirect(RT_WINOPEN, a, 7);
}

/* Answers that stay the same while the window is open are asked once. */
static U RtKnown(int bit, U *held, int id, U arg, U n)
{
    if (!(g_rt_known & (1u << bit))) {
        *held = RtSync(id, &arg, n);
        g_rt_known |= 1u << bit;
    }
    return *held;
}
RT_PROXY U Rt_WIDTH(void) { return RtKnown(0, &g_rt_screen[0], RT_WIDTH, 0, 0); }
RT_PROXY U Rt_HEIGHT(void) { return RtKnown(1, &g_rt_screen[1], RT_HEIGHT, 0, 0); }
RT_PROXY U Rt_MINADDR(U tmu)
{
    return tmu < 2 ? RtKnown(2 + tmu, &g_rt_texmin[tmu], RT_MINADDR, tmu, 1) : RtSync(RT_MINADDR, &tmu, 1);
}
RT_PROXY U Rt_MAXADDR(U tmu)
{
    return tmu < 2 ? RtKnown(4 + tmu, &g_rt_texmax[tmu], RT_MAXADDR, tmu, 1) : RtSync(RT_MAXADDR, &tmu, 1);
}
/* grTexTextureMemRequired only computes from its arguments: no need to wait for the queue. */
RT_PROXY U Rt_MEMREQUIRED(U evenodd, U info)
{
    U a[2] = {evenodd, info};
    return RtInvoke(g_rt_real[RT_MEMREQUIRED], a, 2);
}
#undef U

#define RT_ADDRESS(id, at, name, n) (void *)Rt_##id,
static void *const g_rt_proxy[RT_N] = { RT_PLAIN(RT_ADDRESS) RT_OTHER(RT_ADDRESS) };

static int HookCall(unsigned int site, unsigned int target, const void *to);

/* In place of fxGlideShutdown's second lookup of the pointers, which puts glide2x.dll's own back. */
static int __cdecl __attribute__((force_align_arg_pointer)) RtShutdownHook(void)
{
    RtDrain();
    g_rt_known = 0;
    return ((int (__cdecl *)(void))(g_rt_r3 + RT_RESOLVE))();
}

/* Once the renderer has looked its pointers up (and again if it does so again): the proxies take their place. Called
 * between frames from the game's thread. */
static void RtInstall(void)
{
    static unsigned char *refused;
    unsigned char *b = (unsigned char *)GetModuleHandleA("r_3dfx2.dll"), *at;
    HMODULE glide;
    void **slot;
    DWORD old;
    int i;
    if (!b || b == refused || *(void **)(b + RT_PENDING_AT) == (void *)Rt_PENDING || !*(const int *)(b + RT_RESOLVED))
        return;
    glide = GetModuleHandleA("glide2x.dll");
    if (!glide)
        return;
    for (i = 0; i < RT_N; i++) {
        void *real = (void *)GetProcAddress(glide, g_rt_slot[i].name);
        if (!real || *(void **)(b + g_rt_slot[i].at) != real)
            break;
        g_rt_real[i] = real;
    }
    at = b + RT_RESOLVE_AT;
    if (i != RT_N || at[0] != 0xE8 ||
        (RT_RESOLVE_AT + 5 + *(int *)(at + 1) != RT_RESOLVE &&
         at + 5 + *(int *)(at + 1) != (unsigned char *)RtShutdownHook)) {
        refused = b;
        Log("Render thread: r_3dfx2.dll or glide2x.dll not as expected (%s), Glide called as before",
            i != RT_N ? g_rt_slot[i].name : "shutdown");
        return;
    }
    if (!g_rt_ring) {
        g_rt_ring = VirtualAlloc(NULL, RT_RING, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        g_rt_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
        g_rt_done = CreateEventA(NULL, FALSE, FALSE, NULL);
        g_rt_owner = GetCurrentThreadId();
        __asm__ volatile("fnstcw %0" : "=m"(g_rt_cw));
        __asm__ volatile("stmxcsr %0" : "=m"(g_rt_mxcsr));
        if (g_rt_ring && g_rt_wake && g_rt_done)
            g_rt_thread = g_rt_mode == 2 ? CreateThread(NULL, 0, RtThread, NULL, 0, NULL) : GetCurrentThread();
    }
    g_rt_r3 = b;
    if (!g_rt_thread ||
        (RT_RESOLVE_AT + 5 + *(int *)(at + 1) == RT_RESOLVE &&
         !HookCall((unsigned int)(UINT_PTR)at, (unsigned int)(UINT_PTR)(b + RT_RESOLVE),
                   (const void *)RtShutdownHook))) {
        refused = b;
        Log("Render thread: could not be set up, Glide called as before");
        return;
    }
    for (i = 0; i < RT_N; i++) {
        slot = (void **)(b + g_rt_slot[i].at);
        if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) {
            refused = b;                   /* the ones replaced so far stay correct */
            Log("Render thread: a pointer of r_3dfx2.dll cannot be written");
            return;
        }
        *slot = g_rt_proxy[i];
        VirtualProtect(slot, 4, old, &old);
    }
    g_rt_paces = g_rt_mode == 2;
    Log("Render thread: %d Glide functions %s", RT_N,
        g_rt_mode == 2 ? "recorded and made on a second thread" : "recorded and made at once (check mode)");
}

/* The process is about to end: the queue is emptied and the thread stopped, waiting at most half a second. */
static void RtStop(void)
{
    DWORD since = GetTickCount();
    if (!g_rt_thread || g_rt_mode != 2 || GetCurrentThreadId() == GetThreadId(g_rt_thread))
        return;
    __atomic_store_n(&g_rt_quit, 1, __ATOMIC_SEQ_CST);
    SetEvent(g_rt_wake);
    while (WaitForSingleObject(g_rt_thread, 1) == WAIT_TIMEOUT && GetTickCount() - since < 500) {
        MSG m;
        PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
    }
}

/* INI RenderThread: 2 needs a second processor. */
static void RtMode(void)
{
    DWORD_PTR process = 0, system = 0;
    g_rt_mode = (int)GetPrivateProfileIntA("BuggyTweaks", "RenderThread", 2, g_ini);
    if (g_rt_mode < 0 || g_rt_mode > 2)
        g_rt_mode = 2;
    if (g_rt_mode == 2 && GetProcessAffinityMask(GetCurrentProcess(), &process, &system) && !(process & (process - 1))) {
        Log("Render thread: the game is held to one processor, not used");
        g_rt_mode = 0;
    }
    if (!g_rt_mode)
        Log("Render thread: off");
}

/* The render thread's side of the profile, added to this frame's. */
static void RtProfile(double ms_per_count)
{
    static unsigned int run, swaptime;
    unsigned int r = g_rt_run, s = g_rt_swaptime;
    g_pt[P_RRUN] += (unsigned long long)(r - run) << 4;
    g_pt[P_RSWAP] += (unsigned long long)(s - swaptime) << 4;
    run = r;
    swaptime = s;
    g_pv[V_RGAP] = __atomic_exchange_n(&g_rt_gap, 0, __ATOMIC_RELAXED) * ms_per_count;
}

static int PText(char *text, int size, const double *ms, const double *count)
{
    int i, at = 0;
    for (i = 0; i < P_N + V_N && at < size; i++)
        at += snprintf(text + at, size - at, " %s %.2f", g_pname[i], ms[i]);
    for (i = 0; i < C_N && at < size; i++)
        at += snprintf(text + at, size - at, i < C_INTER ? " %s %.0f" : " %s %.2f", g_cname[i], count[i]);
    return at;
}

/* The CD volume (see PatchMixer): calls passed on to winmm and repeats left out, and the longest one passed on. */
static unsigned int g_mixer_set, g_mixer_skip;
static double g_mixer_worst;

/* Called by Timing as it returns: "entered" is when the game asked for the frame's steps. */
static void ProfileFrame(LONGLONG entered, unsigned int steps)
{
    static LONGLONG last, second;
    static unsigned long long last_tsc;
    static unsigned int frames, slow;
    static double sum_frame, max_frame, sum_busy, max_busy, sum[P_N + V_N], max[P_N + V_N], csum[C_N], cmax[C_N];
    LARGE_INTEGER now;
    unsigned long long tsc = __rdtsc();
    char text[1536];
    int i;
    QueryPerformanceCounter(&now);
    if (last && tsc > last_tsc) {
        double frame = (now.QuadPart - last) * 1000.0 / g_freq.QuadPart;
        double busy = (entered - last) * 1000.0 / g_freq.QuadPart;
        double per_tick = frame / (double)(tsc - last_tsc), ms[P_N + V_N], count[C_N];
        RtProfile(1000.0 / g_freq.QuadPart);
        for (i = 0; i < P_N + V_N; i++) {
            ms[i] = i < P_N ? (double)g_pt[i] * per_tick : g_pv[i - P_N];
            sum[i] += ms[i];
            if (ms[i] > max[i]) max[i] = ms[i];
        }
        for (i = 0; i < C_N; i++) {
            count[i] = g_pc[i];
            csum[i] += count[i];
            if (count[i] > cmax[i]) cmax[i] = count[i];
        }
        busy -= ms[P_WAIT];              /* the waits between a step's frames are idle time */
        if (g_sampling)
            SpikeStep(frame, busy);
        frames++;
        sum_frame += frame;
        sum_busy += busy;
        if (frame > max_frame) max_frame = frame;
        if (busy > max_busy) max_busy = busy;
        if (frame > PROF_SLOW_MS) {
            slow++;
            PText(text, sizeof text, ms, count);
            TLog("TEMP slow t %lu frame %.2f busy %.2f steps %u |%s", (unsigned long)GetTickCount(), frame, busy,
                 steps, text);
        }
        if (now.QuadPart - second >= g_freq.QuadPart) {
            for (i = 0; i < P_N + V_N; i++) sum[i] /= frames;
            for (i = 0; i < C_N; i++) csum[i] /= frames;
            PText(text, sizeof text, sum, csum);
            TLog("TEMP second t %lu frames %u slow %u frame %.2f busy %.2f | avg%s", (unsigned long)GetTickCount(),
                 frames, slow, sum_frame / frames, sum_busy / frames, text);
            PText(text, sizeof text, max, cmax);
            TLog("TEMP second max frame %.2f busy %.2f |%s", max_frame, max_busy, text);
            TLog("TEMP second mixer set %u skipped %u worst %.2f ms", g_mixer_set, g_mixer_skip, g_mixer_worst);
            g_mixer_set = g_mixer_skip = 0;
            g_mixer_worst = 0.0;
            frames = slow = 0;
            sum_frame = max_frame = sum_busy = max_busy = 0.0;
            memset(sum, 0, sizeof sum); memset(max, 0, sizeof max);
            memset(csum, 0, sizeof csum); memset(cmax, 0, sizeof cmax);
            second = now.QuadPart;
        }
    } else
        second = now.QuadPart;
    memset(g_pt, 0, sizeof g_pt);
    memset(g_pc, 0, sizeof g_pc);
    memset(g_pv, 0, sizeof g_pv);
    last = now.QuadPart;
    last_tsc = tsc;
}

static void ReadIni(void)
{
    int r = GetPrivateProfileIntA("BuggyTweaks", "LogicRate", 60, g_ini);
    if (r < 30) r = 30;
    if (r > 120) r = 120;
    g_rate = r;
}

static LONGLONG g_due;              /* when the step being run fell due */
static unsigned int g_steps = 1;    /* and how many steps the limiter returned */

/* Wait until the performance counter reaches "due"; the CPU is given away while there is time. */
static void WaitUntil(LONGLONG due)
{
    LARGE_INTEGER now;
    int phase = Phase(PH_WAIT);
    for (;;) {
        QueryPerformanceCounter(&now);
        if (now.QuadPart >= due)
            break;
        if (due - now.QuadPart > g_freq.QuadPart / 500)   /* more than 2 ms to go: give the CPU away */
            Sleep(1);
    }
    g_phase = phase;
}

static void IniPoll(void);          /* reads the INI again when the file has changed (see Pause menu) */
static void MusicPoll(void);        /* pauses the music while the pause menu is open (see Music) */

/* Wait until at least one logic step is due; return how many are (the game runs them, then draws one frame). */
unsigned int __cdecl __attribute__((force_align_arg_pointer)) Timing(void)
{
    static LONGLONG last;
    LARGE_INTEGER now;
    LONGLONG step;
    unsigned int steps;
    DWORD tick;
    static DWORD flushed;
    LONGLONG entered;

    IniPoll();                       /* before the wait, which absorbs it */
    MusicPoll();
    step = g_freq.QuadPart / g_rate;
    QueryPerformanceCounter(&now);
    entered = now.QuadPart;
    g_tbuffered = 1;
    if (g_tlen && GetTickCount() - flushed >= 1000) {      /* before the wait, which absorbs it */
        flushed = GetTickCount();
        TFlush();
        QueryPerformanceCounter(&now);
    }
    if (!last)
        last = now.QuadPart - step;
    WaitUntil(last + step);
    QueryPerformanceCounter(&now);
    steps = (unsigned int)((now.QuadPart - last) / step);
    if (steps > 5) {                 /* a stall (loading, window moved): do not fast-forward through it */
        steps = 1;
        last = now.QuadPart;
    } else
        last += (LONGLONG)steps * step;   /* keep the time left over */
    g_due = last;
    g_steps = steps;
    tick = GetTickCount();
    *(volatile DWORD *)TICK_NOW = tick;
    *(volatile DWORD *)TICK_LAST = tick;
    *(volatile unsigned int *)STEPS_VAR = steps;
    g_frame++;
    if (g_rt_mode)
        RtInstall();
    if (g_profile)
        ProfileFrame(entered, steps);
    return steps;
}

#define IAT_MESSAGEBOX  0x00AE64ECu   /* bug.exe's import slot for USER32!MessageBoxA */
#define IAT_EXITPROCESS 0x00AE6374u   /* bug.exe's import slot for KERNEL32!ExitProcess */

static void WINAPI QuickExit(UINT code)
{
    RtStop();
    SpikeStop();
    TFlush();
    Log("Quit (code %u): process ended without unloading the DLLs", code);
    TerminateProcess(GetCurrentProcess(), code);
}

/* TEMP diagnostics: write every message box the game shows to the log (one appears when quitting). */
static int (WINAPI *g_msgbox)(HWND, LPCSTR, LPCSTR, UINT);

static int WINAPI LoggedMessageBox(HWND w, LPCSTR text, LPCSTR caption, UINT type)
{
    Log("Message box: [%s] %s (type %#x)", caption ? caption : "", text ? text : "", type);
    return g_msgbox(w, text, caption, type);
}

static int PatchMessageBox(void)
{
    void **slot = (void **)IAT_MESSAGEBOX;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "MessageBoxA") ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    g_msgbox = (int (WINAPI *)(HWND, LPCSTR, LPCSTR, UINT))*slot;
    *slot = (void *)LoggedMessageBox;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

/* CD volume. The game is a PlayStation port and sets the CD volume through the Windows mixer as the PS1 sound chip's,
 * again with the value the mixer already has. Under Wine such a call can restart winmm's device thread and wait about
 * 11 ms for it (seen with the sampler: WINMM_StartDevicesThread under mixerSetControlDetails at 0x486BCD, during the
 * logic), which left that step without its intermediate frame. A call that repeats the last value that was set is
 * answered without asking winmm. */
#define IAT_MIXERSET     0x00AE651Cu  /* bug.exe's import slot for WINMM!mixerSetControlDetails */
#define MIXER_SET_CALL   0x00486BCDu  /* call [IAT_MIXERSET]: the CD volume */
#define MIXER_CONTROLS   4
typedef MMRESULT (WINAPI *MixerSet)(HMIXEROBJ, LPMIXERCONTROLDETAILS, DWORD);
static MixerSet g_mixer;
static struct { HMIXEROBJ mixer; DWORD control, value; int known; } g_mixer_last[MIXER_CONTROLS];

static MMRESULT WINAPI __attribute__((force_align_arg_pointer))
QuietMixerSet(HMIXEROBJ mixer, LPMIXERCONTROLDETAILS d, DWORD flags)
{
    static unsigned int next;
    LARGE_INTEGER before, after;
    MMRESULT result;
    DWORD value = 0;
    double ms;
    /* only the game's form is remembered: one unsigned value of one channel of a control */
    int i, simple = flags == MIXER_OBJECTF_HMIXER && d && d->cbStruct >= sizeof *d && d->cChannels == 1 &&
                    !d->cMultipleItems && d->cbDetails == sizeof value && d->paDetails;
    for (i = 0; simple && i < MIXER_CONTROLS; i++)
        if (g_mixer_last[i].known && g_mixer_last[i].mixer == mixer && g_mixer_last[i].control == d->dwControlID)
            break;
    if (simple) {
        value = *(const DWORD *)d->paDetails;
        if (i < MIXER_CONTROLS && g_mixer_last[i].value == value) {
            g_mixer_skip++;
            return MMSYSERR_NOERROR;
        }
    }
    QueryPerformanceCounter(&before);
    result = g_mixer(mixer, d, flags);
    QueryPerformanceCounter(&after);
    ms = (after.QuadPart - before.QuadPart) * 1000.0 / g_freq.QuadPart;
    g_mixer_set++;
    if (ms > g_mixer_worst) g_mixer_worst = ms;
    if (simple) {
        if (i == MIXER_CONTROLS)
            i = (int)(next++ % MIXER_CONTROLS);
        g_mixer_last[i].mixer = mixer;
        g_mixer_last[i].control = d->dwControlID;
        g_mixer_last[i].value = value;
        g_mixer_last[i].known = result == MMSYSERR_NOERROR;   /* a failed one is asked again */
    }
    return result;
}

static int PatchMixer(void)
{
    static const unsigned char call[6] = {0xFF, 0x15, 0x1C, 0x65, 0xAE, 0x00};
    void **slot = (void **)IAT_MIXERSET;
    DWORD old;
    if (memcmp((const void *)MIXER_SET_CALL, call, sizeof call) || !*slot ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    g_mixer = (MixerSet)*slot;
    *slot = (void *)QuietMixerSet;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

/* Music (see Music at the top). */
#define IAT_MCI          0x00AE652Cu  /* bug.exe's import slot for WINMM!mciSendCommandA */
#define MCI_MODE_CALL    0x004865D1u  /* call [IAT_MCI]: the CD's mode */
#define MUSIC_FIRST      2            /* the first and last audio tracks of the CD */
#define MUSIC_LAST       11
#define CD_DEVICE        0xCD01u      /* the emulated device's number */
#define CD_MIXER         ((HMIXER)(UINT_PTR)0xCD02u)
#define CD_CONTROL       0xCD03u
#define MUSIC_RATE       44100
#define SECTOR_SAMPLES   588          /* a CD frame: 1/75 s */
#define WHOLE_TRACK      0xFFFFFFFFu
#define MUSIC_BUFFERS    4
#define MUSIC_FRAMES     1764         /* 40 ms */

typedef MCIERROR (WINAPI *MciCommand)(MCIDEVICEID, UINT, DWORD_PTR, DWORD_PTR);
static MciCommand g_mci;
static int g_music_files;           /* the CD is emulated from the files */
static int g_music_ok;              /* the MCI calls are hooked: PauseMusic works */
static int g_pause_music;           /* INI PauseMusic (off by default: the PC game kept the music playing) */
static unsigned int g_menu_seen;    /* the frame the pause menu's code last ran in */
static MCIDEVICEID g_cd_device;     /* the disc's own device, without the files */
static int g_cd_paused;             /* and paused by the mod */
static unsigned int g_track_len[MUSIC_LAST + 1];    /* in samples */
static volatile LONG g_music_volume = 0xFFFF;
/* The game's CD volume is the sum of a left and a right volume of the PlayStation's scale (0 to 0x3FFF each, see
 * 0x493F80), so its loudest is 0x7FFE, not 0xFFFF: that is played at the files' full level. */
#define MUSIC_FULL 0x7FFE

/* What the game's thread asks of the music thread. */
static struct {
    CRITICAL_SECTION lock;
    HANDLE wake, thread;
    unsigned int seq;                /* one more for every play and stop */
    int playing, paused;
    int track, end_track;
    unsigned int offset, end_offset; /* samples into "track" and into "end_track" */
} g_music;

static void TrackPath(int track, char *path)
{
    char *s;
    strcpy(path, g_ini);
    s = strrchr(path, '\\');
    s = s ? s + 1 : path;
    snprintf(s, MAX_PATH - (s - path), "Music\\Track%02d.ogg", track);
}

static stb_vorbis *OpenTrack(int track, unsigned int offset)
{
    char path[MAX_PATH];
    stb_vorbis *v;
    int error = 0;
    TrackPath(track, path);
    v = stb_vorbis_open_filename(path, &error, NULL);
    if (v && stb_vorbis_get_info(v).sample_rate != MUSIC_RATE) {
        stb_vorbis_close(v);
        v = NULL;
    }
    if (!v)
        Log("Music: %s could not be opened as a 44.1 kHz Ogg Vorbis file (error %d)", path, error);
    else if (offset)
        stb_vorbis_seek(v, offset);
    return v;
}

/* Decodes, sets the volume and queues. A waveOut buffer that is done, a new command and a change of pause wake it. */
static DWORD WINAPI __attribute__((force_align_arg_pointer)) MusicThread(void *arg)
{
    static short pcm[MUSIC_BUFFERS][MUSIC_FRAMES * 2];
    static WAVEHDR header[MUSIC_BUFFERS];
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, MUSIC_RATE, MUSIC_RATE * 4, 4, 16, 0};
    HWAVEOUT out = NULL;
    stb_vorbis *v = NULL;
    unsigned int seen = 0, pos = 0, offset = 0, end_offset = 0;
    int track = 0, end_track = 0, active = 0, held = 0, silent = 0, i;
    (void)arg;
    for (;;) {
        int start = 0, paused, queued = 0;
        WaitForSingleObject(g_music.wake, 100);
        EnterCriticalSection(&g_music.lock);
        if (g_music.seq != seen) {
            seen = g_music.seq;
            start = 1;
            active = g_music.playing;
            track = g_music.track;
            end_track = g_music.end_track;
            offset = g_music.offset;
            end_offset = g_music.end_offset;
        }
        paused = g_music.paused;
        LeaveCriticalSection(&g_music.lock);
        if (start) {
            if (out) {
                waveOutReset(out);
                waveOutRestart(out);    /* a known state; the pause is put back below */
                held = 0;
            }
            if (v)
                stb_vorbis_close(v);
            v = NULL;
            silent = 0;
            if (active && !out) {
                MMRESULT r = waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)g_music.wake, 0, CALLBACK_EVENT);
                if (r != MMSYSERR_NOERROR) {
                    Log("Music: no sound output (waveOutOpen: %u)", r);
                    out = NULL;
                }
                for (i = 0; out && i < MUSIC_BUFFERS; i++) {
                    header[i].lpData = (LPSTR)pcm[i];
                    header[i].dwBufferLength = sizeof pcm[i];
                    waveOutPrepareHeader(out, &header[i], sizeof header[i]);
                }
            }
            if (active && out) {
                pos = offset;
                v = OpenTrack(track, offset);
            }
            /* without output or file the drive stays "playing": the game would ask again on every frame */
            silent = active && !v;
        }
        if (!out)
            continue;
        if (paused != held) {
            if (paused)
                waveOutPause(out);
            else
                waveOutRestart(out);
            held = paused;
        }
        for (i = 0; i < MUSIC_BUFFERS; i++) {
            int got = 0, j, volume;
            if (header[i].dwFlags & WHDR_INQUEUE) {
                queued++;
                continue;
            }
            while (v && got < MUSIC_FRAMES) {
                unsigned int limit = track == end_track ? end_offset : WHOLE_TRACK;
                unsigned int want = MUSIC_FRAMES - got;
                int n = 0;
                if (pos < limit) {
                    if (want > limit - pos)
                        want = limit - pos;
                    n = stb_vorbis_get_samples_short_interleaved(v, 2, pcm[i] + 2 * got, (int)want * 2);
                }
                if (n > 0) {
                    got += n;
                    pos += n;
                } else {
                    stb_vorbis_close(v);
                    v = NULL;
                    if (track < end_track) {
                        pos = 0;
                        v = OpenTrack(++track, 0);
                        silent = !v;
                    }
                }
            }
            if (!got)
                continue;
            volume = g_music_volume >= MUSIC_FULL ? 0x10000 : (int)(((long long)g_music_volume << 16) / MUSIC_FULL);
            for (j = 0; j < got * 2; j++)
                pcm[i][j] = (short)((pcm[i][j] * volume) >> 16);
            header[i].dwBufferLength = got * 4;
            if (waveOutWrite(out, &header[i], sizeof header[i]) == MMSYSERR_NOERROR)
                queued++;
        }
        if (active && !silent && !v && !queued) {       /* the last sample has been played */
            active = 0;
            EnterCriticalSection(&g_music.lock);
            if (g_music.seq == seen)
                g_music.playing = 0;
            LeaveCriticalSection(&g_music.lock);
        }
    }
    return 0;
}

static void MusicCommand(int playing, int track, unsigned int offset, int end_track, unsigned int end_offset)
{
    EnterCriticalSection(&g_music.lock);
    g_music.seq++;
    g_music.playing = playing;
    g_music.track = track;
    g_music.offset = offset;
    g_music.end_track = end_track;
    g_music.end_offset = end_offset;
    LeaveCriticalSection(&g_music.lock);
    if (playing && !g_music.thread) {    /* not in DllMain: under Wine a new thread starts under the loader lock */
        g_music.thread = CreateThread(NULL, 0, MusicThread, NULL, 0, NULL);
        if (g_music.thread)
            SetThreadPriority(g_music.thread, THREAD_PRIORITY_ABOVE_NORMAL);
    }
    SetEvent(g_music.wake);
}

static unsigned int TmsfSamples(DWORD t)
{
    return ((MCI_TMSF_MINUTE(t) * 60u + MCI_TMSF_SECOND(t)) * 75u + MCI_TMSF_FRAME(t)) * SECTOR_SAMPLES;
}

/* The emulated drive. */
static MCIERROR CdCommand(UINT msg, DWORD_PTR flags, DWORD_PTR param)
{
    switch (msg) {
    case MCI_SET:
        return 0;                    /* the time format (TMSF, the only one the game asks for) */
    case MCI_CLOSE:
    case MCI_STOP:
        MusicCommand(0, 0, 0, 0, 0);
        return 0;
    case MCI_PLAY: {
        const MCI_PLAY_PARMS *p = (const MCI_PLAY_PARMS *)param;
        int track, end = MUSIC_LAST;
        unsigned int end_offset = WHOLE_TRACK;
        if (!p || !(flags & MCI_FROM))
            return MCIERR_MISSING_PARAMETER;
        track = MCI_TMSF_TRACK(p->dwFrom);
        if (flags & MCI_TO) {        /* a position in a track, or a track's start: up to the one before */
            end = MCI_TMSF_TRACK(p->dwTo);
            if (TmsfSamples(p->dwTo))
                end_offset = TmsfSamples(p->dwTo);
            else
                end--;
        }
        if (track < MUSIC_FIRST || end > MUSIC_LAST || end < track)
            return MCIERR_OUTOFRANGE;
        MusicCommand(1, track, TmsfSamples(p->dwFrom), end, end_offset);
        return 0;
    }
    case MCI_STATUS: {
        MCI_STATUS_PARMS *p = (MCI_STATUS_PARMS *)param;
        int track;
        if (!p || !(flags & MCI_STATUS_ITEM))
            return MCIERR_MISSING_PARAMETER;
        track = flags & MCI_TRACK ? (int)p->dwTrack : 0;
        switch (p->dwItem) {
        case MCI_STATUS_MEDIA_PRESENT:    p->dwReturn = TRUE; return 0;
        case MCI_STATUS_NUMBER_OF_TRACKS: p->dwReturn = MUSIC_LAST; return 0;
        case MCI_STATUS_MODE:             /* paused by the menu reads "playing" too */
            p->dwReturn = g_music.playing ? MCI_MODE_PLAY : MCI_MODE_STOP;
            return 0;
        case MCI_CDA_STATUS_TYPE_TRACK:
            if (track < 1 || track > MUSIC_LAST)
                return MCIERR_OUTOFRANGE;
            p->dwReturn = track < MUSIC_FIRST ? MCI_CDA_TRACK_OTHER : MCI_CDA_TRACK_AUDIO;
            return 0;
        case MCI_STATUS_LENGTH: {
            unsigned int sectors;
            if (track < 1 || track > MUSIC_LAST)
                return MCIERR_OUTOFRANGE;
            sectors = g_track_len[track] / SECTOR_SAMPLES;     /* the data track's is not used: 0 */
            p->dwReturn = MCI_MAKE_MSF(sectors / (75 * 60), sectors / 75 % 60, sectors % 75);
            return 0;
        }
        }
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    }
    return MCIERR_UNRECOGNIZED_COMMAND;
}

static void TrackLengths(void)
{
    int i;
    for (i = MUSIC_FIRST; i <= MUSIC_LAST; i++)
        if (!g_track_len[i]) {
            stb_vorbis *v = OpenTrack(i, 0);
            if (v) {
                g_track_len[i] = stb_vorbis_stream_length_in_samples(v);
                stb_vorbis_close(v);
            }
        }
}

/* In place of mciSendCommandA. */
static MCIERROR WINAPI __attribute__((force_align_arg_pointer))
MusicMci(MCIDEVICEID device, UINT msg, DWORD_PTR flags, DWORD_PTR param)
{
    int cd_open = msg == MCI_OPEN && param && (flags & MCI_OPEN_TYPE) && (flags & MCI_OPEN_TYPE_ID) &&
                  LOWORD((DWORD_PTR)((MCI_OPEN_PARMSA *)param)->lpstrDeviceType) == MCI_DEVTYPE_CD_AUDIO;
    MCIERROR result;
    if (g_music_files) {
        if (cd_open) {
            TrackLengths();
            ((MCI_OPEN_PARMSA *)param)->wDeviceID = CD_DEVICE;
            return 0;
        }
        return device == CD_DEVICE ? CdCommand(msg, flags, param) : g_mci(device, msg, flags, param);
    }
    if (device && device == g_cd_device) {       /* the disc's own audio */
        if (msg == MCI_PLAY || msg == MCI_STOP || msg == MCI_CLOSE)
            g_cd_paused = 0;
        else if (g_cd_paused && msg == MCI_STATUS && param && (flags & MCI_STATUS_ITEM) &&
                 ((MCI_STATUS_PARMS *)param)->dwItem == MCI_STATUS_MODE) {
            ((MCI_STATUS_PARMS *)param)->dwReturn = MCI_MODE_PLAY;
            return 0;
        }
    }
    result = g_mci(device, msg, flags, param);
    if (cd_open && !result)
        g_cd_device = ((MCI_OPEN_PARMSA *)param)->wDeviceID;
    return result;
}

/* Every frame, on the game's thread: whether the pause menu holds the music. */
static void MusicPause(int paused)
{
    if (g_music_files) {
        if (paused != g_music.paused) {
            EnterCriticalSection(&g_music.lock);
            g_music.paused = paused;
            LeaveCriticalSection(&g_music.lock);
            SetEvent(g_music.wake);
        }
    } else if (paused && !g_cd_paused && g_cd_device) {
        MCI_STATUS_PARMS status = {0, 0, MCI_STATUS_MODE, 0};
        MCI_GENERIC_PARMS generic = {0};
        if (!g_mci(g_cd_device, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&status) && status.dwReturn == MCI_MODE_PLAY)
            g_cd_paused = !g_mci(g_cd_device, MCI_PAUSE, 0, (DWORD_PTR)&generic);
    } else if (!paused && g_cd_paused) {
        MCI_GENERIC_PARMS generic = {0};
        g_cd_paused = 0;             /* if the drive cannot resume, the game sees it stopped and plays again */
        g_mci(g_cd_device, MCI_RESUME, 0, (DWORD_PTR)&generic);
    }
}

/* The mixer for the emulated drive: one device with the CD's line and its volume. */
static UINT WINAPI CdMixerNumDevs(void) { return 1; }

static MMRESULT WINAPI CdMixerDevCaps(UINT_PTR id, LPMIXERCAPSA caps, UINT size)
{
    (void)id;
    if (caps)
        memset(caps, 0, size);
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerOpen(LPHMIXER mixer, UINT id, DWORD_PTR callback, DWORD_PTR instance, DWORD flags)
{
    (void)id; (void)callback; (void)instance; (void)flags;
    if (mixer)
        *mixer = CD_MIXER;
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerClose(HMIXER mixer)
{
    (void)mixer;
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerLineInfo(HMIXEROBJ mixer, LPMIXERLINEA line, DWORD flags)
{
    (void)mixer; (void)flags;
    if (!line || line->dwComponentType != MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC)
        return MIXERR_INVALLINE;
    line->dwLineID = CD_CONTROL;
    line->cChannels = 2;
    line->cControls = 1;
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerLineControls(HMIXEROBJ mixer, LPMIXERLINECONTROLSA controls, DWORD flags)
{
    MIXERCONTROLA *c;
    (void)mixer; (void)flags;
    if (!controls || !(c = controls->pamxctrl) || controls->cbmxctrl < sizeof *c)
        return MMSYSERR_INVALPARAM;
    memset(c, 0, sizeof *c);
    c->cbStruct = sizeof *c;
    c->dwControlID = CD_CONTROL;
    c->dwControlType = MIXERCONTROL_CONTROLTYPE_VOLUME;
    c->Bounds.dwMaximum = 0xFFFF;
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerSet(HMIXEROBJ mixer, LPMIXERCONTROLDETAILS d, DWORD flags)
{
    DWORD value;
    (void)mixer; (void)flags;
    if (!d || d->cbDetails < sizeof value || !d->paDetails)
        return MMSYSERR_INVALPARAM;
    value = *(const DWORD *)d->paDetails;
    g_music_volume = value > 0xFFFF ? 0xFFFF : (LONG)value;
    {                                                                   /* TEMP: the values the game sets */
        static int lines;
        if (lines++ < 40)
            Log("TEMP music volume %#lx", (unsigned long)value);
    }
    return MMSYSERR_NOERROR;
}

static MMRESULT WINAPI CdMixerGet(HMIXEROBJ mixer, LPMIXERCONTROLDETAILS d, DWORD flags)
{
    (void)mixer; (void)flags;
    if (!d || d->cbDetails < sizeof(DWORD) || !d->paDetails)
        return MMSYSERR_INVALPARAM;
    *(DWORD *)d->paDetails = g_music_volume;
    return MMSYSERR_NOERROR;
}

/* Whether the import slot holds winmm's function (the game folder's winmm.dll, the ASI loader, or the system's). */
static int HoldsWinmm(unsigned int slot, const char *name)
{
    void *f = *(void **)(UINT_PTR)slot;
    DWORD base;
    return f && (f == (void *)GetProcAddress(GetModuleHandleA("winmm.dll"), name) ||
                 !lstrcmpiA(ModName((DWORD)(UINT_PTR)f, &base), "winmm.dll"));
}

/* 1 = the music comes from the files, 0 = the CD's own audio (hooked for the pause), -1 = nothing changed. */
static int PatchMusic(void)
{
    static const unsigned char call[6] = {0xFF, 0x15, 0x2C, 0x65, 0xAE, 0x00};
    static const struct { unsigned int slot; const char *name; const void *hook; } mixer[8] = {
        {0x00AE6504u, "mixerGetLineControlsA", (const void *)CdMixerLineControls},
        {0x00AE6508u, "mixerGetLineInfoA", (const void *)CdMixerLineInfo},
        {0x00AE650Cu, "mixerOpen", (const void *)CdMixerOpen},
        {0x00AE6510u, "mixerGetDevCapsA", (const void *)CdMixerDevCaps},
        {0x00AE6514u, "mixerGetNumDevs", (const void *)CdMixerNumDevs},
        {0x00AE6518u, "mixerClose", (const void *)CdMixerClose},
        {0x00AE651Cu, "mixerSetControlDetails", (const void *)CdMixerSet},
        {0x00AE6520u, "mixerGetControlDetailsA", (const void *)CdMixerGet}};
    char v[16], path[MAX_PATH];
    int i, files = 1;
    DWORD old;
    if (memcmp((const void *)MCI_MODE_CALL, call, sizeof call) || !HoldsWinmm(IAT_MCI, "mciSendCommandA"))
        return -1;
    GetPrivateProfileStringA("BuggyTweaks", "MusicFiles", "auto", v, sizeof v, g_ini);
    if (!lstrcmpiA(v, "off"))
        files = 0;
    for (i = MUSIC_FIRST; files && i <= MUSIC_LAST; i++) {
        TrackPath(i, path);
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
            Log("Music: %s is not there", path);
            files = 0;
        }
    }
    for (i = 0; files && i < 8; i++)
        if (!HoldsWinmm(mixer[i].slot, mixer[i].name)) {
            Log("Music: the import of %s is not as expected, files not used", mixer[i].name);
            files = 0;
        }
    InitializeCriticalSection(&g_music.lock);
    g_music.wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!g_music.wake || !VirtualProtect((void *)IAT_MCI, 4, PAGE_READWRITE, &old))
        return -1;
    g_mci = (MciCommand)*(void **)IAT_MCI;
    *(void **)IAT_MCI = (void *)MusicMci;
    VirtualProtect((void *)IAT_MCI, 4, old, &old);
    g_music_ok = 1;
    if (files && VirtualProtect((void *)mixer[0].slot, sizeof mixer / sizeof *mixer * 4, PAGE_READWRITE, &old)) {
        for (i = 0; i < 8; i++)
            *(const void **)(UINT_PTR)mixer[i].slot = mixer[i].hook;
        VirtualProtect((void *)mixer[0].slot, sizeof mixer / sizeof *mixer * 4, old, &old);
        g_music_files = 1;
    }
    return g_music_files;
}

static int PatchExit(void)
{
    void **slot = (void **)IAT_EXITPROCESS;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "ExitProcess") ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    *slot = (void *)QuickExit;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

#define PROJ_H        0x00AE58E4u   /* projection distance H (loaded from the camera, 160) */
#define PROJ_SITES    164
static int g_hx = 160;              /* H for the screen x: H / k */
static float g_k = 1.0f;

/* ASPECT-BEGIN: no Windows calls up to ASPECT-END. */

/* The value of "key" in [section] of an INI text, without surrounding spaces and quotes, in lower case; 0 if the key
 * is not there. Lines starting with ';' are comments. */
static int ConfValue(const char *text, const char *section, const char *key, char *out, int size)
{
    size_t slen = strlen(section), klen = strlen(key);
    int inside = 0;
    while (*text) {
        const char *end = strchr(text, '\n'), *stop, *p = text;
        if (!end) end = text + strlen(text);
        for (stop = end; stop > text && (stop[-1] == '\r' || stop[-1] == ' ' || stop[-1] == '\t'); stop--)
            ;
        while (p < stop && (*p == ' ' || *p == '\t'))
            p++;
        if (p < stop && *p == '[')
            inside = (size_t)(stop - p) >= slen + 2 && !_strnicmp(p + 1, section, slen) && p[slen + 1] == ']';
        else if (inside && (size_t)(stop - p) > klen && !_strnicmp(p, key, klen)) {
            p += klen;
            while (p < stop && (*p == ' ' || *p == '\t'))
                p++;
            if (p < stop && *p == '=') {
                int n = 0;
                for (p++; p < stop && (*p == ' ' || *p == '\t' || *p == '"'); p++)
                    ;
                while (stop > p && stop[-1] == '"')
                    stop--;
                for (; p < stop && n < size - 1; p++)
                    out[n++] = (char)tolower((unsigned char)*p);
                out[n] = 0;
                return 1;
            }
        }
        text = *end ? end + 1 : end;
    }
    return 0;
}

/* The fixed size of a [Glide] Resolution value ("1920x1080", "1920x1080@60", "h:1920, v:1080, refrate:60"). */
static int ConfSize(const char *value, int *w, int *h)
{
    const char *ph = strstr(value, "h:"), *pv = strstr(value, "v:");
    char *end;
    if (ph && pv) {
        *w = (int)strtol(ph + 2, NULL, 10);
        *h = (int)strtol(pv + 2, NULL, 10);
    } else {
        *w = (int)strtol(value, &end, 10);
        if (end == value || *end != 'x')
            return 0;
        *h = (int)strtol(end + 1, NULL, 10);
    }
    return *w > 0 && *h > 0;
}

/* Width / height of the picture dgVoodoo presents with these settings on a desktop of shape "desktop"; "why" gets
 * the setting that decided it. */
static double ConfShape(const char *conf, double desktop, char *why, int size)
{
    char mode[64] = "unspecified", res[128] = "unforced", full[16] = "true", window[128] = "";
    int w, h;
    ConfValue(conf, "General", "ScalingMode", mode, sizeof mode);
    ConfValue(conf, "General", "FullScreenMode", full, sizeof full);
    ConfValue(conf, "GeneralExt", "WindowedAttributes", window, sizeof window);
    ConfValue(conf, "Glide", "Resolution", res, sizeof res);
    /* The scaling applies to a full screen (or a window of the screen's size). */
    if (strcmp(full, "false") || strstr(window, "fullscreensize")) {
        if (!strcmp(mode, "stretched")) {
            snprintf(why, size, "ScalingMode stretched: the desktop's shape");
            return desktop;
        }
        if (!strncmp(mode, "stretched_4_3", 13)) {
            snprintf(why, size, "ScalingMode %s: 4:3", mode);
            return 4.0 / 3.0;
        }
    }
    if (ConfSize(res, &w, &h)) {
        snprintf(why, size, "Resolution %dx%d", w, h);
        return (double)w / h;
    }
    /* "max..." and "desktop..." take the screen's size, unless scaled by whole factors of the game's size (isf). */
    if ((!strncmp(res, "max", 3) || !strncmp(res, "desktop", 7)) && !strstr(res, "isf")) {
        snprintf(why, size, "Resolution %s: the desktop's shape", res);
        return desktop;
    }
    snprintf(why, size, "Resolution %s: the game's own 4:3", res);
    return 4.0 / 3.0;
}

/* INI Aspect: "w:h" or a number. 1 and the shape, or 0 if it is neither (or out of 1 to 8). */
static int AspectValue(const char *value, double *shape)
{
    char *end;
    double w = strtod(value, &end), h = 1.0;
    if (end == value)
        return 0;
    while (*end == ' ' || *end == '\t') end++;
    if (*end == ':') {
        const char *second = end + 1;
        h = strtod(second, &end);
        if (end == second)
            return 0;
        while (*end == ' ' || *end == '\t') end++;
    }
    if (*end && *end != ';')
        return 0;
    if (!(h > 0.0) || !(w / h >= 1.0 && w / h <= 8.0))
        return 0;
    *shape = w / h;
    return 1;
}

/* ASPECT-END */

static int Renderer3dfx(void);

/* dgVoodoo.conf next to the INI (the game's folder), or 0. */
static int ReadConf(char *text, int size)
{
    char path[MAX_PATH], *s;
    FILE *f;
    int n;
    strcpy(path, g_ini);
    s = strrchr(path, '\\');
    if (!s || (size_t)(s - path) + sizeof "\\dgVoodoo.conf" > sizeof path) return 0;
    strcpy(s + 1, "dgVoodoo.conf");
    f = fopen(path, "rb");
    if (!f) return 0;
    n = (int)fread(text, 1, size - 1, f);
    fclose(f);
    text[n] = 0;
    return 1;
}

/* The shape of the presented picture over 4:3. */
static float ScreenShape(void)
{
    static char conf[65536];
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    double desktop = w > 0 && h > 0 ? (double)w / h : 4.0 / 3.0, shape = desktop;
    char aspect[32], why[192];
    GetPrivateProfileStringA("BuggyTweaks", "Aspect", "auto", aspect, sizeof aspect, g_ini);
    if (AspectValue(aspect, &shape))
        snprintf(why, sizeof why, "INI Aspect = %s", aspect);
    else {
        if (aspect[0] && _strnicmp(aspect, "auto", 4))
            Log("Aspect = %s not understood (auto, w:h or a number from 1 to 8): auto used", aspect);
        if (!Renderer3dfx())
            snprintf(why, sizeof why, "not the 3dfx renderer: the desktop's shape");
        else if (!ReadConf(conf, sizeof conf))
            snprintf(why, sizeof why, "no dgVoodoo.conf: the desktop's shape");
        else {
            char setting[160];
            shape = ConfShape(conf, desktop, setting, sizeof setting);
            snprintf(why, sizeof why, "dgVoodoo.conf, %s", setting);
        }
    }
    Log("Picture shape %.3f (desktop %dx%d): %s", shape, w, h, why);
    return (float)(shape / (4.0 / 3.0));
}

static int PatchImm32(unsigned int at, unsigned int expect, unsigned int value)
{
    DWORD old;
    if (*(volatile unsigned int *)at != expect || !VirtualProtect((void *)at, 4, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    *(volatile unsigned int *)at = value;
    VirtualProtect((void *)at, 4, old, &old);
    return 1;
}

static int PatchWide(void)
{
    static const unsigned char pat[12] = {0xA1, 0xE4, 0x58, 0xAE, 0x00, 0x0F, 0xAF, 0x05, 0xBC, 0x58, 0xAE, 0x00};
    unsigned char *a = (unsigned char *)0x401000, *end = (unsigned char *)0x4A0000;
    unsigned int sites[PROJ_SITES], n = 0, i, half, radius;
    DWORD old;
    g_k = ScreenShape();
    if (g_k <= 1.01f)
        return -1;
    for (; a + sizeof pat <= end; a++)
        if (*a == 0xA1 && !memcmp(a, pat, sizeof pat)) {
            if (n == PROJ_SITES) return 0;
            sites[n++] = (unsigned int)(UINT_PTR)a;
        }
    if (n != PROJ_SITES)
        return 0;
    g_hx = (int)(160.0f / g_k + 0.5f);
    half = (unsigned int)(160.0f * g_k + 0.5f);
    radius = (unsigned int)(sqrtf((160.0f * g_k) * (160.0f * g_k) + 120.0f * 120.0f) + 0.5f);
    if (!PatchImm32(0x40C862, 160, half) || !PatchImm32(0x40C91A, 160, half) ||
        !PatchImm32(0x40C870, 200, radius) || !PatchImm32(0x40C928, 200, radius))
        return 0;
    for (i = 0; i < n; i++) {
        unsigned int *disp = (unsigned int *)(sites[i] + 1);
        VirtualProtect(disp, 4, PAGE_EXECUTE_READWRITE, &old);
        *disp = (unsigned int)(UINT_PTR)&g_hx;
        VirtualProtect(disp, 4, old, &old);
    }
    FlushInstructionCache(GetCurrentProcess(), (void *)0x401000, 0x9F000);
    Log("Wide screen: shape %.3f, x projection H %d (y 160), culling half width %u, radius %u", g_k, g_hx, half, radius);
    return 1;
}

#define DRAW_OTAG     0x004929A0u
/* r_3dfx2.dll (relocated: offsets from its base) */
#define R3_BATCH_N    0xF7C0u       /* number of polygons in the batch */
#define R3_BATCH      0xF7C4u       /* polygon i: int16 vertex count at +0, float x of vertex j at +4 + j*0x3C */
#define R3_STRIDE     0x3C4u
#define R3_VSTRIDE    0x3Cu
#define R3_SCALE_X    0x59F918u     /* double: Glide width / 320 */
#define R3_BIAS       786432.0f     /* snap bias the renderer adds to x and y */

static void Narrow2D(unsigned char *b, unsigned int from, unsigned int to)
{
    double sx = *(double *)(b + R3_SCALE_X);
    float c = R3_BIAS + (float)(160.0 * sx), left = R3_BIAS + 1.0f, right = R3_BIAS + (float)(320.0 * sx) - 1.0f;
    unsigned int i;
    int j, n;
    if (to > 4096) to = 4096;
    for (i = from; i < to; i++) {
        unsigned char *poly = b + R3_BATCH + i * R3_STRIDE;
        float lo = 1e30f, hi = -1e30f;
        n = *(short *)poly;
        if (n <= 0 || n > 16) continue;
        for (j = 0; j < n; j++) {
            float x = *(float *)(poly + 4 + j * R3_VSTRIDE);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (lo <= left && hi >= right)
            continue;                                   /* a full-width fade or backdrop */
        for (j = 0; j < n; j++) {
            float *x = (float *)(poly + 4 + j * R3_VSTRIDE);
            *x = c + (*x - c) / g_k;
        }
    }
}

static void DrawOTag2DNow(void *ot)
{
    unsigned char *b = (unsigned char *)GetModuleHandleA("r_3dfx2.dll");
    unsigned int n0 = b ? *(unsigned int *)(b + R3_BATCH_N) : 0;
    ((void (__cdecl *)(void *))DRAW_OTAG)(ot);
    if (b && g_k > 1.01f)
        Narrow2D(b, n0, *(unsigned int *)(b + R3_BATCH_N));
}


void __cdecl __attribute__((force_align_arg_pointer)) DrawOTag2D(void *ot)
{
    int phase = Phase(PH_2D);
    DrawOTag2DNow(ot);
    g_phase = phase;
}

static int HookCall(unsigned int site, unsigned int target, const void *to)
{
    unsigned char code[5] = {0xE8};
    int rel = (int)((UINT_PTR)to - (site + 5));
    DWORD old;
    if (*(unsigned char *)site != 0xE8 || site + 5 + *(int *)(site + 1) != target ||
        !VirtualProtect((void *)site, 5, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel, 4);
    memcpy((void *)site, code, 5);
    VirtualProtect((void *)site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)site, 5);
    return 1;
}

static int Calls(unsigned int site, unsigned int target)
{
    return *(unsigned char *)site == 0xE8 && site + 5 + *(int *)(site + 1) == target;
}

/* Subpixel precision */
#define SUB_BITS      3
#define SUBPIXEL      (1 << SUB_BITS)     /* S: screen units per original unit */
#define CODE_FIRST    0x00401000u
#define CODE_END      0x0049F000u     /* end of .text's last page */
#define SCR_SX        0x00AE58F4u   /* projected x, and the copies SX0..SX2 of a polygon's vertices */
#define SCR_SY        0x00AE5904u
#define VIEW_X        0x00AE58BCu
#define VIEW_Y        0x00AE58C0u
#define CENTRE_X      0x00AE58C8u
#define CENTRE_Y      0x00AE58CCu
/* r_3dfx2.dll: the draw environment (the scale is R3_SCALE_X above, y follows it) */
#define R3_SCALE_Y    0x59F920u     /* double */
#define R3_OFS_X      0xD2F0u       /* int16 draw offset x, y at +4 */
#define R3_CLIP_MIN   0x59FD30u     /* int32 x, y */
#define R3_CLIP_MAX   0x59FD3Cu     /* int32 x, y */

static int g_hy = 160 * SUBPIXEL;   /* H * S for the screen y */
static int g_znear = 80;            /* near branch: drawn as if at max(z, this) instead of at H (INI NearPlane) */
static int g_zdiv;                  /* scratch of the near stub */
static int g_persp;                 /* the depths of the projected points are recorded */
static int g_nearclip;              /* near clipping plane in view units, 0 off (INI NearClip) */

/* Perspective correction: the depths of the projected points */
#define VIEW_Z        0x00AE58C4u
#define W_ONE         (1 << 20)           /* W of a point at depth H (nearer ones too): u * W fits an int32 */
#define DEPTH_SIZE    65536u
#define DEPTH_PROBES  8u
#define CLAMP_ALL     (0x400 * SUBPIXEL)  /* the projection's clamp */

typedef struct { unsigned int key, w, frame; } Depth;   /* w 0: two depths at one point */
/* The recorded points exist twice: bank 0 for the game's own frames, bank 1 for the intermediate ones, so that
 * rendering those does not touch what the step's frame, built before them and drawn after them, recorded. */
#define BANKS         2
static Depth g_depth_bank[BANKS][DEPTH_SIZE], *g_depth = g_depth_bank[0];

static unsigned int DepthKey(int x, int y)
{
    return (unsigned int)(x & 0xFFFF) | (unsigned int)y << 16;
}

static unsigned int DepthSlot(unsigned int key, unsigned int probe)
{
    return ((key * 0x9E3779B1u >> 16) + probe) & (DEPTH_SIZE - 1);
}

static void DepthPut(unsigned int key, unsigned int w)
{
    Depth *free_slot = NULL, *e;
    unsigned int i;
    for (i = 0; i < DEPTH_PROBES; i++) {
        e = &g_depth[DepthSlot(key, i)];
        if (g_frame - e->frame > 1) {
            if (!free_slot) free_slot = e;
        } else if (e->key == key) {
            if (e->frame != g_frame)
                e->w = w;
            else if (e->w && (w > e->w ? w - e->w : e->w - w) > e->w / 16)
                e->w = 0;
            e->frame = g_frame;
            return;
        }
    }
    if (free_slot) {
        free_slot->key = key;
        free_slot->w = w;
        free_slot->frame = g_frame;
    }
}

/* The point's W: 0 ambiguous, -1 not recorded. */
static int DepthGet(unsigned int key)
{
    unsigned int i;
    for (i = 0; i < DEPTH_PROBES; i++) {
        const Depth *e = &g_depth[DepthSlot(key, i)];
        if (e->key == key && g_frame - e->frame <= 1)
            return (int)e->w;
    }
    return -1;
}

/* Near clipping: the exact view coordinates (1/FINE units) of the point drawn at a screen point, and the screen centre
 * it was projected with. Different points can be drawn at one place (near branch, clamps): each gets its own entry. */
#define FINE_BITS     8
#define FINE          (1 << FINE_BITS)    /* view coordinates with fractions: 1/256 view units */
#define VIEW_SAME     (2 * FINE)          /* the same point, projected by different code */
#define VIEW_CANDS    4

typedef struct { unsigned int key, frame; int v[3]; short cx, cy; } View;
static View g_view_bank[BANKS][DEPTH_SIZE], *g_view = g_view_bank[0];
/* each entry's key and frame once more, 8 bytes each: probing for a point reads these only (one cache line) */
typedef struct { unsigned int key, frame; } ViewTag;
static ViewTag g_vtag_bank[BANKS][DEPTH_SIZE], *g_vtag = g_vtag_bank[0];

static void ViewPut(unsigned int key, const long long *v, int cx, int cy)
{
    View *slot = NULL, *e;
    unsigned int i, at;
    for (i = 0; i < DEPTH_PROBES; i++) {
        unsigned int age;
        const ViewTag *t;
        at = DepthSlot(key, i);
        t = &g_vtag[at];
        age = g_frame - t->frame;
        if (t->key == key && age == 0) {
            e = &g_view[at];
            if (llabs(v[0] - e->v[0]) <= VIEW_SAME && llabs(v[1] - e->v[1]) <= VIEW_SAME &&
                llabs(v[2] - e->v[2]) <= VIEW_SAME && e->cx == cx && e->cy == cy)
                return;
        } else if (!slot && (age > 1 || t->key == key))
            slot = &g_view[at];
    }
    if (!slot)
        return;
    slot->key = key;
    slot->frame = g_frame;
    g_vtag[slot - g_view].key = key;
    g_vtag[slot - g_view].frame = g_frame;
    for (i = 0; i < 3; i++)
        slot->v[i] = (int)v[i];
    slot->cx = (short)cx;
    slot->cy = (short)cy;
}

/* The points drawn at "key", this frame's if there are any. */
static int ViewGet(unsigned int key, const View **found)
{
    unsigned int i, age;
    int n = 0;
    for (age = 0; !n && age <= 1; age++)
        for (i = 0; i < DEPTH_PROBES && n < VIEW_CANDS; i++) {
            unsigned int at = DepthSlot(key, i);
            if (g_vtag[at].key == key && g_frame - g_vtag[at].frame == age)
                found[n++] = &g_view[at];
        }
    return n;
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Own depths (see the top): the projections in order, and where each primitive was added among them. */
#define REC_SIZE      (1u << 17)          /* projections kept: several frames' */
#define REC_WINDOW    128u                /* a subdivided polygon's 25 grid points, or a whole one's 4, and more */

typedef struct { View view; unsigned int cell, w; } Record;   /* view.key: the point; cell: as a cell clamps it */
typedef struct { const unsigned char *prim; unsigned int seq, frame; int car; } Added;
static Record g_rec_bank[BANKS][REC_SIZE], *g_rec = g_rec_bank[0];
static unsigned int g_seq;                /* projections recorded so far */
static Added g_added_bank[BANKS][65536], *g_added = g_added_bank[0];

static void RecordPut(unsigned int key, unsigned int cell, unsigned int w, const long long *v, int cx, int cy)
{
    Record *r = &g_rec[g_seq++ & (REC_SIZE - 1)];
    int i;
    r->view.key = key;
    r->view.frame = g_frame;
    for (i = 0; i < 3; i++)
        r->view.v[i] = (int)v[i];
    r->view.cx = (short)cx;
    r->view.cy = (short)cy;
    r->cell = cell;
    r->w = w;
}

static int g_cardraw;                     /* a car is being drawn */

static void NoteAdded(const unsigned char *prim)
{
    Added *a = &g_added[((UINT_PTR)prim >> 4) & 65535u];
    a->prim = prim;
    a->seq = g_seq;
    a->frame = g_frame;
    a->car = g_cardraw;
}

static int AddedByCar(const unsigned char *prim)
{
    const Added *a = &g_added[((UINT_PTR)prim >> 4) & 65535u];
    return a->prim == prim && g_frame - a->frame <= 1 && a->car;
}

/* The projections of the vertices drawn at key[0..n-1] (n 1 to 4) that were made for this primitive: for each, the
 * last one before it was added, or NULL. One pass for all of them. */
__attribute__((target("sse2"))) static void OwnRecords(const unsigned char *prim, int n, const unsigned int *key,
                                                       const Record **own)
{
    const Added *a = &g_added[((UINT_PTR)prim >> 4) & 65535u];
    unsigned int i, seq = a->seq, want;
    __m128i keys;
    int j;
    for (j = 0; j < n; j++)
        own[j] = NULL;
    if (a->prim != prim || g_frame - a->frame > 1 || g_seq - seq > REC_SIZE - REC_WINDOW)
        return;
    keys = _mm_set_epi32((int)key[n > 3 ? 3 : 0], (int)key[n > 2 ? 2 : 0], (int)key[n > 1 ? 1 : 0], (int)key[0]);
    want = (1u << n) - 1;
    for (i = 1; i <= REC_WINDOW && i <= seq; i++) {
        const Record *r = &g_rec[(seq - i) & (REC_SIZE - 1)];
        __m128i hit = _mm_or_si128(_mm_cmpeq_epi32(keys, _mm_set1_epi32((int)r->view.key)),
                                   _mm_cmpeq_epi32(keys, _mm_set1_epi32((int)r->cell)));
        unsigned int m = (unsigned int)_mm_movemask_ps(_mm_castsi128_ps(hit)) & want;
        if (!m || g_frame - r->view.frame > 1)
            continue;
        want &= ~m;
        for (; m; m &= m - 1)
            own[__builtin_ctz(m)] = r;
        if (!want)
            break;
    }
}

/* In place of FUN_00407EC9 (all of it): adds a primitive to a drawing list. */
unsigned int __cdecl __attribute__((force_align_arg_pointer)) AddPrim(unsigned int *ot, unsigned int *prim,
                                                                      unsigned int len)
{
    unsigned int next = *ot;
    (void)len;
    NoteAdded((const unsigned char *)prim);
    *ot = (unsigned int)(UINT_PTR)prim | 1u;
    *prim = next;
    return next;
}

static int g_diag;                  /* INI Diagnostics: the TEMP counters and their lines below */

/* TEMP diagnostic, drawing unchanged: how the textured polygons of the cars are drawn. The points projected while a
 * car is drawn are noted, so its polygons are known again in the renderer. Needs SteadyCars (its draw hooks). */
#define CAR_POINTS    16384u
static struct { unsigned int key, frame; } g_carpt[CAR_POINTS];
static struct {
    unsigned int export[4], exact, missed, ambiguous, rebuilt;
    double spread;                                      /* largest W ratio within one polygon, - 1 */
    double len_lo, len_hi, skew;                        /* wheel matrices: drawn / game row length; game's skew */
    unsigned int smooth;                                /* polygons given exact screen positions */
    double moved;                                       /* and the farthest a vertex was moved, in subpixels */
} g_carlog = {.len_lo = 1e9};

static void CarPointPut(unsigned int key)
{
    unsigned int i = (key * 0x9E3779B1u >> 16) & (CAR_POINTS - 1);
    g_carpt[i].key = key;
    g_carpt[i].frame = g_frame;
}

static int CarPoint(unsigned int key)
{
    unsigned int i = (key * 0x9E3779B1u >> 16) & (CAR_POINTS - 1);
    return g_carpt[i].key == key && g_frame - g_carpt[i].frame <= 1;
}

/* Rows of the wheels' matrices (after the body's 9 entries): the drawn ones against the game's. A length that changes
 * or rows not at right angles change the wheel's shape itself. */
static void CarWheelShape(const short *game, const short *drawn, int count)
{
    int m, i, j, k;
    for (m = 9; m + 9 <= count; m += 9) {
        double len[3];
        for (i = 0; i < 3; i++) {
            double g = 0.0, d = 0.0;
            for (k = 0; k < 3; k++) {
                g += (double)game[m + i * 3 + k] * game[m + i * 3 + k];
                d += (double)drawn[m + i * 3 + k] * drawn[m + i * 3 + k];
            }
            len[i] = sqrt(g);
            if (g > 0.0) {
                double r = sqrt(d / g);
                if (r < g_carlog.len_lo) g_carlog.len_lo = r;
                if (r > g_carlog.len_hi) g_carlog.len_hi = r;
            }
        }
        for (i = 0; i < 3; i++) {
            double dot = 0.0;
            j = (i + 1) % 3;
            for (k = 0; k < 3; k++)
                dot += (double)game[m + i * 3 + k] * game[m + j * 3 + k];
            if (len[i] > 0.0 && len[j] > 0.0 && fabs(dot) / (len[i] * len[j]) > g_carlog.skew)
                g_carlog.skew = fabs(dot) / (len[i] * len[j]);
        }
    }
}

/* Fine camera (see the top). The offsets the game rotates are whole units; "exact" is the offset in 1/4096 units. */
#define GTE_ROTATE    0x00493360u       /* cdecl (in[3], out[3]): out = R * in >> 12, truncated towards zero */
#define GTE_R         0x00AE5840u       /* its matrix R (4096 = 1), int16 */
#define GTE_TR_X      0x00AE5948u       /* the translation added to each rotated vertex */
#define GTE_TR_Y      0x00AE594Cu
#define GTE_TR_Z      0x00AE5944u
#define FINE_MAX      (8 * FINE)        /* a difference of 8 view units would mean a wrong assumption: not applied */

enum { FINE_SECTOR, FINE_OBJECT, FINE_POINT, FINE_ANTENNA, FINE_SHADOW };

static const struct { unsigned int at, kind; } g_fine_site[9] = {
    {0x40FCC8, FINE_SECTOR},            /* FUN_0040FBE4: ground tiles */
    {0x412D41, FINE_SECTOR},            /* FUN_00412C5D: the other sectors */
    {0x428DEE, FINE_OBJECT},            /* FUN_00428CE1: scenery objects */
    {0x42A56A, FINE_OBJECT},            /* FUN_0042A45D: car bodies and wheels */
    {0x43EC02, FINE_OBJECT},            /* FUN_0043EAE6: wheel dust */
    {0x4404B2, FINE_ANTENNA},           /* FUN_0043F45E */
    {0x44123F, FINE_SHADOW},            /* FUN_00440ED1: car shadows */
    {0x464A41, FINE_POINT},             /* FUN_00464935 and FUN_00464AF8: particles, flares, trails */
    {0x464C04, FINE_POINT},
};

static const unsigned char g_column[3][3] = {{1, 4, 0}, {6, 7, 5}, {9, 10, 8}};   /* R's int16 per row (x, y, z) */
static int g_fine;                      /* the last recorded translation is valid */
static int g_fine_tr[3], g_fine_d[3];   /* it, and what to add to it in 1/FINE view units */

/* In place of the rotation at the nine sites. "frame" is the drawing function's ebp: [+8] the camera, [+0xC] what is
 * drawn. Integer code only, as the game's caller expects. */
void __cdecl __attribute__((force_align_arg_pointer)) FineRotate(const int *in, int *out, const unsigned char *frame,
                                                                 unsigned int ret)
{
    const unsigned char *cam = *(const unsigned char *const *)(frame + 8);
    const unsigned char *what = *(const unsigned char *const *)(frame + 12);
    const int *pos = (const int *)(cam + 0x1C);
    long long exact[3];
    unsigned int k;
    int i, j, d[3];

    unsigned long long began;

    ((void (__cdecl *)(const int *, int *))GTE_ROTATE)(in, out);
    began = PStart();
    g_fine = 0;
    for (k = 0; k < 9 && g_fine_site[k].at + 5 != ret; k++)
        ;
    if (k == 9)
        return;
    for (i = 0; i < 3; i++) {
        long long whole = (long long)in[i] * 4096;
        switch (g_fine_site[k].kind) {
        case FINE_SECTOR:                       /* in = sector - camera / 4096 */
            exact[i] = whole - pos[i] % 4096;
            break;
        case FINE_OBJECT:                       /* in = (object - camera) / 4096, the object's position at +4 */
            exact[i] = whole + (*(const int *)(what + 4 + i * 4) - pos[i]) % 4096;
            break;
        case FINE_POINT:
            exact[i] = whole + (*(const int *)(what + i * 4) - pos[i]) % 4096;
            break;
        case FINE_ANTENNA:                      /* in = whole offset on the car + (car - camera) / 4096 */
            exact[i] = whole + (*(const int *)(what + 0x1B0 + i * 4) - pos[i]) % 4096;
            break;
        default: {                              /* the shadow's centre: the mean of the wheels and their ground */
            const unsigned char *w = what + (i == 1 ? 0x2B4 : 0x2F8 + i * 4);
            long long sum = 0;
            for (j = 0; j < 4; j++)
                sum += *(const int *)(w + j * 0x110);
            exact[i] = sum / 4 - pos[i];
        }
        }
    }
    for (i = 0; i < 3; i++) {
        long long sum = 0, fine;
        for (j = 0; j < 3; j++)
            sum += ((const short *)GTE_R)[g_column[i][j]] * exact[j];
        fine = ((sum + (1 << (23 - FINE_BITS))) >> (24 - FINE_BITS)) - (long long)out[i] * FINE;
        if (fine > FINE_MAX || fine < -FINE_MAX) {
            PEnd(P_FINE, began);
            return;
        }
        d[i] = (int)fine;
    }
    for (i = 0; i < 3; i++) {
        g_fine_tr[i] = out[i];
        g_fine_d[i] = d[i];
    }
    g_fine = 1;
    PEnd(P_FINE, began);
}

/* The rotation's call: FineRotate also gets the caller's frame and where it was called from. */
void FineRotateEntry(void);
__asm__(".text\n\t.globl _FineRotateEntry\n_FineRotateEntry:\n\tpushl (%esp)\n\tpushl %ebp\n\tpushl 16(%esp)\n"
        "\tpushl 16(%esp)\n\tcall _FineRotate\n\taddl $16, %esp\n\tret\n");

/* Fine subdivision (see the top). Grid point r, c of a subdivided polygon is number r * 5 + c; its corners are 0, 4,
 * 20 and 24 (the subdividers' 3rd, 4th, 1st and 2nd argument). Subdividers 0 and 3 fill it bilinearly, 1 and 4 as two
 * triangles split from point 0 to 24, 2 and 5 split from 4 to 20. The heightfield subdividers keep the grid of polygon n
 * at GRID_FIELD + 200 * n, the others one at GRID_QUAD: int16 x, y, z and 2 unused bytes per point. */
#define GRID_FIELD    0x004A2970u
#define GRID_QUAD     0x00AE1248u
#define GRID_POINTS   25
#define GRID_OFF      8             /* units: the game's point is never further from the exact one */
#define UV_OFF        (8 * 16)      /* 1/16 texel: nor its u, v */

typedef struct {
    int on;                         /* a subdivider is running */
    int split;                      /* how it fills the grid: 0 bilinear, 1 diagonal 0-24, 2 diagonal 4-20 */
    int draw;                       /* how the drawn points are made: as the whole polygon is split (planar) */
    const short *grid;
    int corner[4][3];               /* the parent's vertices, in grid order: points 0, 4, 20, 24 */
    int uv[4][2];                   /* and their u, v, inset, in 1/16 texel */
    int rgb[4][3];                  /* their colours, up to 128 (the renderer doubles them and stops at 255) */
    int depth[4];                   /* and view z, as drawn */
    unsigned int xy[GRID_POINTS];   /* where each grid point was drawn (clamped as a cell's) */
    unsigned int drawn;             /* bit per point: xy is set */
} Subdivision;
static Subdivision g_sub;
static int g_finesub;               /* INI FineSubdivision */
static int g_planar;                /* INI PlanarSubdivision */
/* the screen clamps of a subdivided polygon's points, as QueueLocalClamps leaves them */
static int g_cell_lo = -160 * SUBPIXEL, g_cell_hi_x = 480 * SUBPIXEL, g_cell_hi_y = 416 * SUBPIXEL;

/* A value of the four corners at grid point k, in 1/16 of its unit: split as in g_sub.split. */
static int Interpolate(int split, int k, int v0, int v4, int v20, int v24)
{
    int r = k / 5, c = k % 5;
    if (split == 1)
        return 16 * v0 + 4 * (c >= r ? c * (v4 - v0) + r * (v24 - v4) : r * (v20 - v0) + c * (v24 - v20));
    if (split == 2)
        return c + r <= 4 ? 16 * v0 + 4 * (c * (v4 - v0) + r * (v20 - v0))
                          : 16 * v24 + 4 * ((4 - c) * (v20 - v24) + (4 - r) * (v4 - v24));
    return (4 - r) * ((4 - c) * v0 + c * v4) + r * ((4 - c) * v20 + c * v24);
}

/* The exact position (1/16 units) of the model vertex p, on the surface it is drawn on; returns its grid point, or
 * -1. The game's split tells whether p is that grid point. */
static int SubPoint(const int p[3], int exact[3])
{
    static const unsigned char point[4] = {0, 4, 20, 24};
    int i, j, k;
    for (i = 0; i < 3; i++)
        exact[i] = p[i] * 16;
    if (!g_sub.on)
        return -1;
    for (j = 0; j < 4; j++)          /* corners first: they are drawn before the grid is made */
        if (!memcmp(p, g_sub.corner[j], sizeof g_sub.corner[j]))
            return point[j];
    for (k = 0; k < GRID_POINTS; k++) {
        const short *v = g_sub.grid + k * 4;
        int e[3];
        if (v[0] != p[0] || v[1] != p[1] || v[2] != p[2])
            continue;
        for (i = 0; i < 3; i++) {
            e[i] = Interpolate(g_sub.split, k, g_sub.corner[0][i], g_sub.corner[1][i], g_sub.corner[2][i],
                               g_sub.corner[3][i]);
            if (abs(e[i] - p[i] * 16) > GRID_OFF * 16)
                return -1;
        }
        for (i = 0; i < 3; i++)
            exact[i] = Interpolate(g_sub.draw, k, g_sub.corner[0][i], g_sub.corner[1][i], g_sub.corner[2][i],
                                   g_sub.corner[3][i]);
        return k;
    }
    return -1;
}

/* The vertex just projected is input "set" (the globals SX0..SX2's vertices are rotated from): if the game's view
 * coordinates are (R * v >> 12) + T of it, "view" (1/FINE units) gets them with the fraction, at the exact point. */
static int ExactView(int set, long long view[3], int *point)
{
    static const unsigned int input[3][3] = {{0x00AE5928u, 0x00AE5934u, 0x00AE5940u},
                                             {0x00AE5920u, 0x00AE592Cu, 0x00AE5938u},
                                             {0x00AE5924u, 0x00AE5930u, 0x00AE593Cu}};
    static const unsigned int tr[3] = {GTE_TR_X, GTE_TR_Y, GTE_TR_Z};
    const short *r = (const short *)GTE_R;
    long long whole[3];
    int p[3], e[3], i, j;
    for (j = 0; j < 3; j++)
        p[j] = *(volatile int *)input[set][j];
    for (i = 0; i < 3; i++) {
        long long sum = 0;
        for (j = 0; j < 3; j++)
            sum += (long long)r[g_column[i][j]] * p[j];
        if ((int)(sum >> 12) + *(volatile int *)tr[i] != *(volatile int *)(VIEW_X + i * 4))
            return 0;
        whole[i] = sum;
    }
    if (!g_sub.on) {                     /* the point is p itself: its rotation is made already */
        *point = -1;
        for (i = 0; i < 3; i++)
            view[i] = ((whole[i] * 16 + (1 << (15 - FINE_BITS))) >> (16 - FINE_BITS)) +
                      (long long)*(volatile int *)tr[i] * FINE;
        return 1;
    }
    *point = SubPoint(p, e);
    for (i = 0; i < 3; i++) {
        long long sum = 0;           /* 4096 * 16 = 1 */
        for (j = 0; j < 3; j++)
            sum += (long long)r[g_column[i][j]] * e[j];
        view[i] = ((sum + (1 << (15 - FINE_BITS))) >> (16 - FINE_BITS)) + (long long)*(volatile int *)tr[i] * FINE;
    }
    return 1;
}

/* a * b / d truncated towards zero, as the 64-bit integer division, which is a slow library call on 32-bit x86: a
 * double holds these products exactly (under 2^53) and its quotient truncates to the same integer (d under 2^31). The
 * SSE registers only: the FPU is the game's. A tiny d (not met in practice) takes the integer division. */
static inline __attribute__((always_inline, target("sse2"))) int MulDivTrunc(int a, int b, int d)
{
    if (d < 16 * FINE)
        return (int)((long long)a * b / d);
    return _mm_cvttsd_si32(_mm_div_sd(_mm_mul_sd(_mm_cvtsi32_sd(_mm_setzero_pd(), a),
                                                 _mm_cvtsi32_sd(_mm_setzero_pd(), b)),
                                      _mm_cvtsi32_sd(_mm_setzero_pd(), d)));
}

/* Called from every projection once the screen centre is added (integer code and SSE only: the game's registers are
 * saved by the stub, the FPU is not), with the set of input globals the vertex came from (-1: unknown): the point is
 * projected again with the fine camera and subdivision, and its depth recorded. */
void __cdecl __attribute__((force_align_arg_pointer, target("sse2"))) ProjectionEnd(int set)
{
    int h = *(volatile int *)PROJ_H, z = *(volatile int *)VIEW_Z;
    int fine = g_fine && *(volatile int *)GTE_TR_X == g_fine_tr[0] && *(volatile int *)GTE_TR_Y == g_fine_tr[1] &&
               *(volatile int *)GTE_TR_Z == g_fine_tr[2];
    long long view[3], zz;
    int x, y, cx, cy, i, exact, point = -1;
    unsigned int w = W_ONE;
    unsigned long long began = PStartFine(), part;
    PCount(C_PROJ);
    for (i = 0; i < 3; i++)
        view[i] = (long long)*(volatile int *)(VIEW_X + i * 4) * FINE;
    part = PStartFine();
    exact = g_finesub && set >= 0 && ExactView(set, view, &point);
    PEndFine(P_SUB, part);
    if (fine)
        for (i = 0; i < 3; i++)
            view[i] += g_fine_d[i];
    zz = view[2];                                                          /* depth in 1/FINE view units */
    if (z <= h && zz < (long long)g_znear * FINE)                          /* the near branch draws from g_znear */
        zz = (long long)g_znear * FINE;
    if ((fine || exact) && zz > 0) {
        *(volatile int *)SCR_SX = *(volatile int *)CENTRE_X + MulDivTrunc(g_hx, (int)view[0], (int)zz);
        *(volatile int *)SCR_SY = *(volatile int *)CENTRE_Y + MulDivTrunc(g_hy, (int)view[1], (int)zz);
    }
    /* Near clipping rebuilds what is nearer than NearPlane from its view coordinates, but finds them by the screen
     * point, and there points of one line along the view share it: moved by up to 3 subpixels, by their depth */
    if (g_nearclip && view[2] < (long long)g_znear * FINE) {
        unsigned int spread = (unsigned int)(view[2] >> FINE_BITS) * 0x9E3779B1u >> 28;
        *(volatile int *)SCR_SX += spread & 3;
        *(volatile int *)SCR_SY += spread >> 2;
    }
    if (!g_persp && point < 0) {
        PEndFine(P_PROJ, began);
        return;
    }
    x = Clamp(*(volatile int *)SCR_SX, -CLAMP_ALL, CLAMP_ALL);
    y = Clamp(*(volatile int *)SCR_SY, -CLAMP_ALL, CLAMP_ALL);
    cx = Clamp(x, g_cell_lo, g_cell_hi_x);
    cy = Clamp(y, g_cell_lo, g_cell_hi_y);
    if (point >= 0) {
        g_sub.xy[point] = DepthKey(cx, cy);
        g_sub.drawn |= 1u << point;
    }
    if (!g_persp) {
        PEndFine(P_PROJ, began);
        return;
    }
    part = PStartFine();
    if (g_cardraw && g_diag)
        CarPointPut(DepthKey(x, y));
    if (h > 0 && zz > 0)
        w = (unsigned int)MulDivTrunc(h * FINE, W_ONE, (int)zz);
    if (!w) w = 1;
    RecordPut(DepthKey(x, y), DepthKey(cx, cy), w, view, *(volatile int *)CENTRE_X, *(volatile int *)CENTRE_Y);
    DepthPut(DepthKey(x, y), w);
    if (cx != x || cy != y)                              /* subdivided polygons clamp their points again */
        DepthPut(DepthKey(cx, cy), w);
    if (g_nearclip) {
        int centre_x = *(volatile int *)CENTRE_X, centre_y = *(volatile int *)CENTRE_Y;
        ViewPut(DepthKey(x, y), view, centre_x, centre_y);
        if (cx != x || cy != y)
            ViewPut(DepthKey(cx, cy), view, centre_x, centre_y);
    }
    PEndFine(P_RECORD, part);
    PEndFine(P_PROJ, began);
}

/* Perspective correction: the 3dfx renderer (r_3dfx2.dll, offsets from its base) */
#define R3_CLIP_Y     0x6720u       /* cdecl (in, out): clips {int *vertices, int16 count} in y */
#define R3_SHRINK     0x7350u       /* cdecl (n): moves each u, v of the clipped polygon 1 towards the centre */
#define R3_CLIPPED    0x59F508u     /* the clipped polygon: int[8] per vertex, x, y, +8 free, u, v, r, g, b */
#define R3_MAX_POLYS  6000
#define GV_OOW        0x20u         /* GrVertex: oow, then TMU0's sow, tow, oow */
#define GV_SOW        0x24u
#define GV_TOW        0x28u
#define GV_OOW0       0x2Cu

typedef struct { int *v; short n; } ClipList;
typedef struct { unsigned short poly, n; int w[16]; int exact; float dx[16], dy[16]; } Corrected;

static Corrected g_corr[R3_MAX_POLYS];
static unsigned int g_ncorr;
static int g_in3d, g_premultiplied;    /* the polygon being clipped holds u * W, v * W, already inset */
static int g_depthbuf;                 /* INI DepthBuffer */
static double g_zk;                    /* the polygon being clipped: depth W = its vertices' field 2 * g_zk; 0 none */
static unsigned int g_depthed;
static unsigned char *g_r3;
static unsigned int g_hits, g_misses, g_ambiguous, g_clipped, g_behind, g_screen, g_resolved;
static unsigned int g_own, g_shared, g_screenonly;    /* TEMP diagnostic: how vertices got their depth */
/* Texture inset of whole corrected polygons, in 1/16 texel (INI UVShrink). The renderer moves every u, v one texel
 * towards the polygon's centre so bilinear filtering does not pick up the next image in the texture page; half a
 * texel is what the filter needs, and a whole one squeezes small polygons visibly. */
static int g_shrink = 8;

/* Subdivided polygons: the cells, found again in the renderer by their address and screen points */
#define ADD_PRIM      0x00407EC9u   /* cdecl (ot entry, primitive, length): adds a primitive to a drawing list */
#define CELL_SLOTS    65536u

typedef struct {
    const unsigned char *prim;
    unsigned int xy[3];
    int fine;                       /* duv holds what to add to each vertex's u, v, in 1/16 texel */
    short duv[4][2];
} Cell;
static Cell g_cell_bank[BANKS][CELL_SLOTS], *g_cell = g_cell_bank[0];
static int g_cells;                 /* bug.exe is patched */
static int g_cells_ready;           /* and the renderer is hooked: the cells are not inset there */
static int g_cell_parent;           /* the running subdivider got the inset copy */
static unsigned int g_ncells;
const unsigned char *g_prim;        /* the primitive the renderer is drawing (PreClipEntry) */

#define CELL_XY(prim, j)  (*(const unsigned int *)((prim) + 0x08 + (j) * 0x0C))

static Cell *CellSlot(const unsigned char *prim)
{
    return &g_cell[((UINT_PTR)prim >> 4) & (CELL_SLOTS - 1)];
}

/* A textured gouraud quad: x, y of its vertices 0, 1 and 3 (the renderer does not change them). */
static void CellPoints(const unsigned char *prim, unsigned int *xy)
{
    xy[0] = *(const unsigned int *)(prim + 0x08);
    xy[1] = *(const unsigned int *)(prim + 0x14);
    xy[2] = *(const unsigned int *)(prim + 0x2C);
}

/* The cell's exact u, v: each vertex's grid point is found by where it was drawn. */
static void CellUV(Cell *c, const unsigned char *prim)
{
    int j, k, a;
    c->fine = g_sub.on;
    if (!c->fine)
        return;
    memset(c->duv, 0, sizeof c->duv);
    for (j = 0; j < 4; j++)
        for (a = 0; a < 2; a++) {
            int best = UV_OFF + 1;       /* points clamped onto one screen point: the nearest u, v is the vertex's */
            for (k = 0; k < GRID_POINTS; k++) {
                int d;
                if (!(g_sub.drawn >> k & 1) || g_sub.xy[k] != CELL_XY(prim, j))
                    continue;
                d = (Interpolate(g_planar ? g_sub.draw : 0, k, g_sub.uv[0][a], g_sub.uv[1][a], g_sub.uv[2][a],
                                 g_sub.uv[3][a]) + 8) / 16
                    - prim[0x0C + j * 0x0C + a] * 16;
                if (abs(d) < abs(best))
                    best = d;
            }
            if (abs(best) <= UV_OFF)
                c->duv[j][a] = (short)best;
        }
}

/* The grid point of the parent's diagonal 0-24 drawn at xy, or -1. */
static int DiagonalPoint(unsigned int xy)
{
    int k;
    for (k = 0; k < GRID_POINTS; k += 6)
        if ((g_sub.drawn >> k & 1) && g_sub.xy[k] == xy)
            return k;
    return -1;
}

/* Planar subdivision: the renderer splits a cell from its vertex 1 to 2. Subdividers 0 and 3 put the cells on the
 * parent's diagonal with that diagonal from vertex 0 to 3: their vertices are turned by one (colour, x, y, u, v; the
 * code, CLUT and texture page stay in their places). */
static void AlignCell(unsigned char *prim)
{
    static const unsigned char from[4] = {1, 3, 0, 2};
    unsigned char old[4][12];
    int j, a, b;
    if (!g_sub.on || g_sub.split != 0 || g_sub.draw == 0)
        return;
    for (j = 0; j < 4; j++)              /* a vertex collapsed onto another: the game culled one triangle */
        for (a = j + 1; a < 4; a++)
            if (CELL_XY(prim, j) == CELL_XY(prim, a))
                return;
    a = DiagonalPoint(CELL_XY(prim, 0));
    b = DiagonalPoint(CELL_XY(prim, 3));
    if (a < 0 || b < 0 || abs(a - b) != 6)
        return;
    memcpy(old, prim + 0x04, sizeof old);
    for (j = 0; j < 4; j++) {
        unsigned char *v = prim + 0x04 + j * 0x0C;
        memcpy(v, old[from[j]], 3);
        memcpy(v + 4, old[from[j]] + 4, 4);
        memcpy(v + 8, old[from[j]] + 8, 2);
    }
}

/* The grid point a cell's vertex j was made from, or -1: of the points drawn at its screen point (several when
 * clamped or collapsed), the one whose u, v the game would give it. */
static int VertexPoint(const unsigned char *prim, int j)
{
    int k, a, d, found = -1, best = 2 * UV_OFF + 1;
    for (k = 0; k < GRID_POINTS; k++) {
        if (!(g_sub.drawn >> k & 1) || g_sub.xy[k] != CELL_XY(prim, j))
            continue;
        for (a = 0, d = 0; a < 2; a++)
            d += abs((Interpolate(0, k, g_sub.uv[0][a], g_sub.uv[1][a], g_sub.uv[2][a], g_sub.uv[3][a]) + 8) / 16
                     - prim[0x0C + j * 0x0C + a] * 16);
        if (d < best) {
            best = d;
            found = k;
        }
    }
    return found;
}

/* Planar subdivision: the cell's gouraud colours are those of the whole polygon at the same places. The renderer
 * takes colours linearly across the screen (not with perspective, as u, v), so within each of the two triangles the
 * corners weigh by their place in 3D times their depth. */
static void CellColour(unsigned char *prim)
{
    int i, j, k, a, w, sum;
    if (!g_sub.on || !g_planar)
        return;
    for (j = 0; j < 4; j++) {
        k = VertexPoint(prim, j);
        if (k < 0)
            continue;
        w = Interpolate(g_sub.draw, k, g_sub.depth[0], g_sub.depth[1], g_sub.depth[2], g_sub.depth[3]);
        for (a = 0; a < 3; a++) {
            int v[4];
            for (i = 0; i < 4; i++)
                v[i] = g_sub.rgb[i][a] * g_sub.depth[i];
            sum = Interpolate(g_sub.draw, k, v[0], v[1], v[2], v[3]);
            prim[0x04 + j * 0x0C + a] = (unsigned char)((sum + w / 2) / w);
        }
    }
}

/* In place of the subdividers' calls that add a cell to the list. */
void __cdecl __attribute__((force_align_arg_pointer)) AddCell(void *ot, unsigned char *prim, unsigned int len)
{
    unsigned long long began = PStart();
    PCount(C_CELLS);
    AlignCell(prim);
    CellColour(prim);
    if (g_cell_parent) {
        Cell *c = CellSlot(prim);
        c->prim = prim;
        CellPoints(prim, c->xy);
        CellUV(c, prim);
    }
    PEnd(P_SUB, began);
    ((void (__cdecl *)(void *, void *, unsigned int))ADD_PRIM)(ot, prim, len);
}

static int IsCell(const unsigned char *prim)
{
    const Cell *c = CellSlot(prim);
    unsigned int xy[3];
    if (c->prim != prim)
        return 0;
    CellPoints(prim, xy);
    return !memcmp(xy, c->xy, sizeof xy);
}

/* Called before each subdivider with the parent's four u, v words (u in the low byte, v above it, CLUT or texture
 * page in the high half): returns the words the subdivider shall use. */
const unsigned int * __cdecl __attribute__((force_align_arg_pointer)) InsetParent(const unsigned int *uv)
{
    static unsigned int copy[4];
    int i, shift, sum;
    g_cell_parent = g_cells_ready;
    if (!g_cell_parent || g_shrink < 8)              /* the bytes hold whole texels: UVShrink rounded to 0 or 1 */
        return uv;
    memcpy(copy, uv, sizeof copy);
    for (shift = 0; shift <= 8; shift += 8) {
        for (i = 0, sum = 0; i < 4; i++)
            sum += (uv[i] >> shift) & 0xFF;
        for (i = 0; i < 4; i++) {                    /* as the renderer: 1 towards the mean, + on a tie */
            int t = (uv[i] >> shift) & 0xFF;
            if (4 * t > sum) t--;
            else if (t < 255) t++;
            copy[i] = (copy[i] & ~(0xFFu << shift)) | (unsigned int)t << shift;
        }
    }
    return copy;
}

/* Called before each subdivider (number 0 to 5: the first three build heightfield grids) with its 13 arguments: the
 * parent's vertices and u, v are noted for the exact grid, and the 12th is replaced by the inset copy. */
void __cdecl __attribute__((force_align_arg_pointer)) SubBegin(int number, unsigned int *args)
{
    static const unsigned char arg[4] = {2, 3, 0, 1};     /* the arguments of grid points 0, 4, 20, 24 */
    const unsigned int *uv = (const unsigned int *)args[11];
    int i, j, a;
    unsigned long long began = PStart();
    g_sub.on = 0;
    g_sub.drawn = 0;
    if (g_finesub) {
        g_sub.grid = (const short *)(number < 3 ? GRID_FIELD + ((args[5] - 0x89C180u) >> 2) * 200 : GRID_QUAD);
        for (j = 0; j < 4; j++) {
            const short *v = (const short *)args[arg[j]];
            const unsigned char *rgb = (const unsigned char *)args[7 + arg[j]];    /* arguments 8 to 11 */
            const short *r = (const short *)GTE_R;
            int sum = 0, z, nearest = g_nearclip ? g_nearclip : g_znear;
            for (i = 0; i < 3; i++) {
                g_sub.corner[j][i] = v[i];
                g_sub.rgb[j][i] = rgb[i] < 128 ? rgb[i] : 128;
                sum += r[g_column[2][i]] * v[i];
            }
            z = (sum >> 12) + *(volatile int *)GTE_TR_Z;
            g_sub.depth[j] = Clamp(z, nearest, 0xFFFF);
        }
        for (a = 0; a < 2; a++) {
            int t[4], sum = 0;
            for (i = 0; i < 4; i++) {                     /* the 13th argument is added to the first word */
                t[i] = (int)((uv[i] + (i ? 0 : args[12])) >> a * 8 & 0xFF);
                sum += t[i];
            }
            for (j = 0; j < 4; j++) {                     /* inset by UVShrink/16, as a whole polygon */
                int u = t[arg[j]];
                g_sub.uv[j][a] = u * 16 + (4 * u > sum ? -g_shrink : g_shrink);
            }
        }
        g_sub.split = number % 3;
        g_sub.draw = !g_planar ? g_sub.split : number % 3 == 2 ? 2 : 1;
        g_sub.on = 1;
    }
    args[11] = (unsigned int)(UINT_PTR)InsetParent(uv);
    PEnd(P_SUB, began);
}

void __cdecl __attribute__((force_align_arg_pointer)) SubEnd(void)
{
    g_sub.on = 0;
}

/* A premultiplied cell's vertices get its exact u, v, found again by their screen points. */
static void FineCellUV(ClipList *in, const int *w, int ox, int oy)
{
    const Cell *c;
    int i, j;
    if (!g_cells || !IsCell(g_prim))
        return;
    c = CellSlot(g_prim);
    if (!c->fine)
        return;
    for (i = 0; i < in->n; i++) {
        int *v = in->v + i * 8;
        unsigned int xy = DepthKey(v[0] - ox, v[1] - oy);
        for (j = 0; j < 4 && CELL_XY(g_prim, j) != xy; j++)
            ;
        if (j == 4)
            continue;
        v[3] += (int)((long long)c->duv[j][0] * w[i] / 16);
        v[4] += (int)((long long)c->duv[j][1] * w[i] / 16);
    }
}

/* Near clipping (see the top). The renderer's quads arrive as a ring split along vertices 0 and 2. */
#define NEAR_MAX      8             /* a quad clipped by one plane, with the diagonal's cut: 6 */
static int g_clip[4];               /* the screen rectangle of the 3D: min x, y, max x, y, in ClipList units */
typedef struct { double p[3], a[5]; } Point;       /* view coordinates; u, v, r, g, b */

/* Where the edge from "back" (behind the plane) to "front" crosses it; always that way round, so the polygons on both
 * sides of an edge cut it at the same point. */
static Point Cut(const Point *back, const Point *front, double zc)
{
    double t = (zc - back->p[2]) / (front->p[2] - back->p[2]);
    Point c;
    int i;
    for (i = 0; i < 3; i++)
        c.p[i] = back->p[i] + t * (front->p[i] - back->p[i]);
    for (i = 0; i < 5; i++)
        c.a[i] = back->a[i] + t * (front->a[i] - back->a[i]);
    c.p[2] = zc;
    return c;
}

/* Which of the points drawn at each vertex's screen point are this polygon's: those closest together (two vertices on
 * one screen point are two different points). */
static void ChooseViews(int n, const View *cand[4][VIEW_CANDS], const int *count,
                        const View **chosen)
{
    double best = 1e300;
    int c, i, j, k, combos = 1;
    for (i = 0; i < n; i++) {
        chosen[i] = cand[i][0];
        combos *= count[i];
    }
    for (c = 0; combos > 1 && c < combos; c++) {
        const View *v[4];
        double size = 0.0;
        for (i = 0, k = c; i < n; i++) {
            v[i] = cand[i][k % count[i]];
            k /= count[i];
        }
        for (i = 0; i < n; i++)
            for (j = i + 1; j < n; j++) {
                if (v[i] == v[j] && count[i] > 1)
                    size += 1e200;
                for (k = 0; k < 3; k++) {
                    double d = (double)v[i]->v[k] - v[j]->v[k];
                    size += d * d;
                }
            }
        if (size < best) {
            best = size;
            memcpy(chosen, v, n * sizeof *v);
        }
    }
}

/* Exact cars (see the top): the car polygon being clipped, its vertices as ints (ClipList units) and what to add to
 * each to get the position its view coordinates project to. */
#define EXACT_OFF     1.5           /* subpixels: the int is a truncation; farther it was clamped or drawn elsewhere */
typedef struct { int n, d0, d1; int x[NEAR_MAX], y[NEAR_MAX]; float dx[NEAR_MAX], dy[NEAR_MAX]; } Exact;
static Exact g_exact;               /* n 0: none */
static int g_exactcars;             /* INI ExactCars */
static int g_carpoly;               /* the polygon being clipped is a car's and gets exact positions */

/* Vertex i of g_exact: drawn at the int point (x, y), its view coordinates v (any unit) and the screen centre cx, cy;
 * the screen offset ox, oy is part of x, y. */
static void ExactVertex(int i, int x, int y, const double *v, int cx, int cy, int ox, int oy)
{
    double dx = 0.0, dy = 0.0;
    if (v[2] > 0.0) {
        dx = (cx + ox - x) + g_hx * v[0] / v[2];
        dy = (cy + oy - y) + g_hy * v[1] / v[2];
        if (fabs(dx) > EXACT_OFF || fabs(dy) > EXACT_OFF)
            dx = dy = 0.0;
    }
    g_exact.x[i] = x;
    g_exact.y[i] = y;
    g_exact.dx[i] = (float)dx;
    g_exact.dy[i] = (float)dy;
}

/* What to add to the clipped vertex at (x, y): a vertex of the polygon takes its own, a point cut on an edge (or on
 * the quad's diagonal) the two ends' at its place between them. */
static void ExactDelta(int x, int y, float *dx, float *dy)
{
    const Exact *e = &g_exact;
    double best = 4.0, bt = 0.0;        /* within 2 subpixels of an edge */
    int i, a = -1, b = -1;
    *dx = *dy = 0.0f;
    for (i = 0; i < e->n && a < 0; i++)
        if (e->x[i] == x && e->y[i] == y)
            a = b = i;
    for (i = 0; b != a || a < 0; i++) {
        int from, to;
        double ex, ey, len, t, px, py;
        if (i > e->n)                   /* the n edges, then the diagonal */
            break;
        from = i < e->n ? i : e->d0;
        to = i < e->n ? (i + 1) % e->n : e->d1;
        if (from < 0 || to < 0)
            continue;
        ex = e->x[to] - e->x[from];
        ey = e->y[to] - e->y[from];
        len = ex * ex + ey * ey;
        t = len > 0.0 ? ((x - e->x[from]) * ex + (y - e->y[from]) * ey) / len : 0.0;
        t = t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t;
        px = e->x[from] + t * ex - x;
        py = e->y[from] + t * ey - y;
        if (px * px + py * py < best) {
            best = px * px + py * py;
            bt = t;
            a = from;
            b = to;
        }
    }
    if (a < 0)
        return;
    if (x > g_clip[0] && x < g_clip[2])          /* a point on a screen edge stays on it */
        *dx = (float)(e->dx[a] + bt * (e->dx[b] - e->dx[a]));
    if (y > g_clip[1] && y < g_clip[3])
        *dy = (float)(e->dy[a] + bt * (e->dy[b] - e->dy[a]));
}

/* h * W_ONE * FINE / z truncated, at least 1; z > 0. The dividend is under 2^53, so the double quotient truncates to
 * the integer one (as in MulDivTrunc), without the 64-bit division's library call. */
__attribute__((noinline, target("sse2"))) static int DepthOver(int h, int z)
{
    int w = _mm_cvttsd_si32(_mm_div_sd(_mm_mul_sd(_mm_cvtsi32_sd(_mm_setzero_pd(), h),
                                                  _mm_set_sd((double)W_ONE * FINE)),
                                       _mm_cvtsi32_sd(_mm_setzero_pd(), z)));
    return w < 1 ? 1 : w;
}

/* 1 if a vertex of "in" is not drawn where its view coordinates put it: behind the clipping plane, nearer than
 * NearPlane (the near branch: its W is wrong too) or more than a subpixel off their projection. Truncated exactly as
 * in doubles (see MulDivTrunc), without changing the FPU's rounding mode for every vertex. */
__attribute__((noinline, target("sse2"))) static int Strays(const ClipList *in, const View *const *view, int ox,
                                                            int oy)
{
    int i, zc = g_nearclip * FINE, zn = g_znear * FINE;
    for (i = 0; i < in->n; i++) {
        const int *v = in->v + i * 8;
        const View *w = view[i];
        if (w->v[2] < zc || w->v[2] < zn || abs(w->cx + MulDivTrunc(g_hx, w->v[0], w->v[2]) - (v[0] - ox)) > 1 ||
            abs(w->cy + MulDivTrunc(g_hy, w->v[1], w->v[2]) - (v[1] - oy)) > 1)
            return 1;
    }
    return 0;
}

/* The polygon to draw instead of "in", when one of its vertices is not drawn where it belongs; NULL to keep "in".
 * d0, d1: its vertices at the two ends of the quad's diagonal, -1 if it has none.
 * own: each vertex's own projection, or NULL; those vertices are looked up by screen point.
 * When "in" is kept and its points are known, w gets each vertex's W and *known is set: two points of one screen point
 * are told apart by their polygon, where the depth table can only call them ambiguous (affine for as long as they
 * coincide: the texture flickered). */
static ClipList *NearPolygon(const ClipList *in, const Record *const *own, int ox, int oy, int *d0, int *d1, int *w,
                             int *known)
{
    static int out[NEAR_MAX + 1][8];                  /* the clipper reads one vertex before an empty list */
    static ClipList list;
    const View *cand[4][VIEW_CANDS], *view[4];
    unsigned int key[4];
    int count[4], front[4], i, j, k, m = 0, first = 0, rebuild = 0, n = in->n, cell;
    double zc = (double)g_nearclip * FINE, nearest = 1e300, mean[2] = {0.0, 0.0};
    Point p[4], q[NEAR_MAX];

    if (n < 3)
        return NULL;
    for (i = 0; i < n; i++) {
        const int *v = in->v + i * 8;
        key[i] = DepthKey(v[0] - ox, v[1] - oy);
        if (own[i]) {
            cand[i][0] = &own[i]->view;
            count[i] = 1;
        } else
            count[i] = ViewGet(key[i], cand[i]);
        if (!count[i])
            return NULL;
    }
    ChooseViews(n, cand, count, view);
    rebuild = Strays(in, view, ox, oy);
    if (!rebuild) {
        for (i = 0; i < n; i++) {
            if (own[i] && !g_diag)                  /* its own projection's W is taken instead */
                w[i] = 0;
            else
                w[i] = DepthOver(*(volatile int *)PROJ_H, view[i]->v[2]);
        }
        *known = 1;
        return NULL;
    }
    for (i = 0; i < n; i++) {
        for (k = 0; k < 3; k++)
            p[i].p[k] = view[i]->v[k];
        for (k = 0; k < 5; k++)
            p[i].a[k] = in->v[i * 8 + 3 + k];
        front[i] = p[i].p[2] >= zc;
    }

    /* u, v as a whole polygon's: a cell's exact ones, else inset towards the polygon's centre, both before clipping
     * so that they do not depend on where the plane cuts */
    cell = g_cells && IsCell(g_prim);
    if (cell) {
        const Cell *c = CellSlot(g_prim);
        for (i = 0; c->fine && i < n; i++) {
            for (j = 0; j < 4 && CELL_XY(g_prim, j) != key[i]; j++)
                ;
            if (j < 4)
                for (k = 0; k < 2; k++)
                    p[i].a[k] += c->duv[j][k] / 16.0;
        }
    } else
        for (k = 0; k < 2; k++) {
            for (i = 0; i < n; i++)
                mean[k] += p[i].a[k] / n;
            for (i = 0; i < n; i++)
                p[i].a[k] += (p[i].a[k] > mean[k] ? -g_shrink : g_shrink) / 16.0;
        }

    /* Sutherland-Hodgman, starting on an end of a quad's diagonal 0-2 in front of the plane: where the plane crosses
     * the diagonal the crossing is a vertex (d1), so ScreenClip keeps the two triangles as they were. */
    if (n == 4 && !front[0] && front[2])
        first = 2;
    *d0 = *d1 = -1;
    for (k = 0; k < n; k++) {
        i = (first + k) % n;
        j = (i + 1) % n;
        if (n == 4 && k == 2 && front[first]) {          /* the other end of the diagonal, or where it is cut */
            *d0 = 0;
            *d1 = m;
            if (!front[i])
                q[m++] = Cut(&p[i], &p[first], zc);
        }
        if (front[i])
            q[m++] = p[i];
        if (front[i] != front[j])
            q[m++] = front[i] ? Cut(&p[j], &p[i], zc) : Cut(&p[i], &p[j], zc);
    }

    for (i = 0; i < m; i++)
        if (q[i].p[2] < nearest)
            nearest = q[i].p[2];
    g_zk = (double)*(volatile int *)PROJ_H * FINE / nearest;          /* back from relative W to the table's */
    for (i = 0; i < m; i++) {
        int *v = out[i + 1];
        /* only the ratios of one polygon's W matter: the nearest vertex gets W_ONE, so u * W fits an int32 */
        int w = (int)(W_ONE * (nearest / q[i].p[2]) + 0.5);
        if (w < 1) w = 1;
        v[0] = view[0]->cx + (int)(g_hx * q[i].p[0] / q[i].p[2]) + ox;
        v[1] = view[0]->cy + (int)(g_hy * q[i].p[1] / q[i].p[2]) + oy;
        v[2] = w;
        v[3] = (int)(q[i].a[0] * w);
        v[4] = (int)(q[i].a[1] * w);
        for (k = 2; k < 5; k++)
            v[3 + k] = (int)(q[i].a[k] + 0.5);
        if (g_carpoly)
            ExactVertex(i, v[0], v[1], q[i].p, view[0]->cx, view[0]->cy, ox, oy);
    }
    if (g_carpoly) {
        g_exact.n = m;
        g_exact.d0 = *d0;
        g_exact.d1 = *d1;
    }
    list.v = out[1];
    list.n = (short)m;
    return &list;
}

/* Screen clipping (see the top). A corner is a ClipList vertex; "diag": the edge to the next one is the diagonal. */
typedef struct { double c[8]; int diag; } Corner;
#define RING_MAX      32            /* a ring of 6 against 4 edges, even a concave one */
#define BATCH_VERTS   16            /* vertices of a batch polygon */

static int ClipEdge(const Corner *in, int n, int axis, int high, double bound, Corner *out)
{
    int i, k, m = 0;
    for (i = 0; i < n; i++) {
        const Corner *a = &in[i], *b = &in[(i + 1) % n];
        int ain = high ? a->c[axis] <= bound : a->c[axis] >= bound;
        int bin = high ? b->c[axis] <= bound : b->c[axis] >= bound;
        if (ain)
            out[m++] = *a;
        if (ain != bin) {       /* always from inside to outside: both triangles cut the diagonal at the same point */
            const Corner *from = ain ? a : b, *to = ain ? b : a;
            double t = (bound - from->c[axis]) / (to->c[axis] - from->c[axis]);
            for (k = 0; k < 8; k++)
                out[m].c[k] = from->c[k] + t * (to->c[k] - from->c[k]);
            out[m].c[axis] = bound;
            out[m].diag = ain ? 0 : a->diag;
            m++;
        }
    }
    return m;
}

/* The ring's vertices "from" to "to", clipped to the screen; its closing edge is the diagonal if "diag". */
static int ClipPiece(const ClipList *in, int from, int to, int diag, unsigned int crossed, Corner *out)
{
    Corner tmp[RING_MAX], *cur = out, *other = tmp;
    int i, k, n = 0;
    for (i = from;; i = (i + 1) % in->n) {
        for (k = 0; k < 8; k++)
            out[n].c[k] = in->v[i * 8 + k];
        out[n++].diag = 0;
        if (i == to)
            break;
    }
    out[n - 1].diag = diag;
    /* only the edges some vertex is beyond ("crossed", bit per edge x0, y0, x1, y1): an edge nothing is beyond would
     * copy the ring as it is, and cutting at one edge cannot take a vertex beyond another */
    for (k = 0; k < 4 && n; k++)
        if (crossed >> k & 1) {
            Corner *swap = cur;
            n = ClipEdge(cur, n, k & 1, k >> 1, g_clip[k], other);
            cur = other;
            other = swap;
        }
    if (cur != out)
        memcpy(out, cur, n * sizeof *out);
    return n;
}

/* floor(v + 0.5) as an int, without the library call: |v| stays far below 2^31. */
static inline __attribute__((always_inline, target("sse2"))) int RoundHalfUp(double v)
{
    __m128d t = _mm_set_sd(v + 0.5);
    int r = _mm_cvttsd_si32(t);
    return r - _mm_comigt_sd(_mm_cvtsi32_sd(_mm_setzero_pd(), r), t);
}

static int DiagonalEdge(const Corner *ring, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (ring[i].diag)
            return i;
    return -1;
}

/* Twice the area of a convex ring. */
static double Area(const Corner *ring, int n)
{
    double sum = 0.0;
    int i;
    for (i = 1; i + 1 < n; i++)
        sum += (ring[i].c[0] - ring[0].c[0]) * (ring[i + 1].c[1] - ring[0].c[1]) -
               (ring[i].c[1] - ring[0].c[1]) * (ring[i + 1].c[0] - ring[0].c[0]);
    return fabs(sum);
}

/* Which side of the diagonal d0-d1 the vertex i is on. */
static double Side(const ClipList *in, int d0, int d1, int i)
{
    const int *a = in->v + d0 * 8, *b = in->v + d1 * 8, *c = in->v + i * 8;
    return (double)(b[0] - a[0]) * (c[1] - a[1]) - (double)(b[1] - a[1]) * (c[0] - a[0]);
}

/* The polygon "in" clipped to the screen, its two triangles (on either side of the diagonal d0-d1) kept; NULL to leave
 * it to the renderer (it draws "in" right as it is, or a shape one fan cannot draw). The renderer draws a fan from the
 * first vertex: with an end of the clipped diagonal first, every triangle of the fan lies in one of the two pieces.
 * Each of its two clippers hands a polygon that is inside on from its last vertex, so the ring is given to them turned
 * back by two (a whole quad stays split from vertex 0 to 2 by that turn). */
__attribute__((target("sse2"))) static ClipList *ScreenClip(const ClipList *in, int d0, int d1)
{
    static int out[BATCH_VERTS + 1][8];               /* the clipper reads one vertex before an empty list */
    static ClipList list;
    Corner a[RING_MAX], b[RING_MAX], ring[2 * RING_MAX];
    int i, j, k, na, nb = 0, m = 0;
    unsigned int crossed = 0, beyond = 15;          /* the edges some vertex, and every vertex, is beyond */

    for (i = 0; i < in->n; i++) {
        const int *v = in->v + i * 8;
        unsigned int code = (unsigned int)(v[0] < g_clip[0]) | (unsigned int)(v[1] < g_clip[1]) << 1 |
                            (unsigned int)(v[0] > g_clip[2]) << 2 | (unsigned int)(v[1] > g_clip[3]) << 3;
        crossed |= code;
        beyond &= code;
    }
    if (!crossed && (d0 < 0 || (d0 == 0 && in->n == 4)))
        return NULL;
    if (beyond && in->n > 0) {                      /* all beyond one edge: nothing is left */
        list.v = out[1];
        list.n = 0;
        return &list;
    }
    if (d0 < 0)
        na = ClipPiece(in, 0, in->n - 1, 0, crossed, a);
    else {
        na = ClipPiece(in, d0, d1, 1, crossed, a);
        nb = ClipPiece(in, d1, d0, 1, crossed, b);
    }
    i = DiagonalEdge(a, na);
    k = DiagonalEdge(b, nb);
    if (!na || !nb || i < 0 || k < 0) {
        /* One piece on the screen, or none. Two without the diagonal between them are apart if the quad is concave
         * (left to the renderer), or lie on each other (folded, or vertex 1 on 3): then the larger one, as the
         * renderer's clipping of such a ring left holes. */
        if (na && nb && Side(in, d0, d1, (d0 + 1) % in->n) * Side(in, d0, d1, (d1 + 1) % in->n) < 0)
            return NULL;
        const Corner *p = !nb || (na && Area(a, na) >= Area(b, nb)) ? a : b;
        for (j = 0, i = p == a ? na : nb; j < i; j++)
            ring[m++] = p[j];
    } else {
        for (j = 0; j < na; j++)                      /* from one end of the diagonal round to the other */
            ring[m++] = a[(i + 1 + j) % na];
        for (j = 0; j < nb - 2; j++)                  /* and back through the other piece */
            ring[m++] = b[(k + 2 + j) % nb];
    }
    if (m > BATCH_VERTS)
        return NULL;
    if (m < 3)
        m = 0;
    for (i = 0; i < m; i++)
        for (k = 0; k < 8; k++)
            out[i + 1][k] = RoundHalfUp(ring[(i + 2) % m].c[k]);
    list.v = out[1];
    list.n = (short)m;
    return &list;
}

/* u, v become u * W, v * W, inset by UVShrink/16 towards the whole polygon's centre (the renderer's shrink, before any
 * clipping so that it does not depend on where the screen cuts). A subdivided cell's are inset already. */
static void Premultiply(ClipList *in, const int *w)
{
    int cell = g_cells && IsCell(g_prim), i, k;
    for (k = 3; k < 5; k++) {
        int sum = 0;
        for (i = 0; i < in->n; i++)
            sum += in->v[i * 8 + k];
        for (i = 0; i < in->n; i++) {
            int *p = in->v + i * 8 + k;
            int d = cell ? 0 : *p * in->n > sum ? -g_shrink : g_shrink;
            *p = (int)((long long)(*p * 16 + d) * w[i] / 16);
        }
    }
    for (i = 0; i < in->n; i++)
        in->v[i * 8 + 2] = w[i];
}

/* TEMP diagnostic: how often the screen point alone would have given a vertex another depth. */
static void CountOwn(const Record *own, unsigned int key)
{
    int w;
    if (!own) {
        g_screenonly++;
        return;
    }
    g_own++;
    w = DepthGet(key);
    if (w >= 0 && (unsigned int)abs(w - (int)own->w) > own->w / 64)
        g_shared++;
}

/* TEMP diagnostic: which polygons have vertices no projection recorded (one frame's first ones, in the fourth second
 * of 3D). */
static int g_misslog;

static void LogMissed(const ClipList *in, int ox, int oy, int missed, int site)
{
    char text[200];
    int i, at = 0;
    for (i = 0; i < in->n; i++) {
        const int *v = in->v + i * 8;
        at += snprintf(text + at, sizeof text - at, " (%d,%d uv %d,%d%s)", v[0] - ox, v[1] - oy, v[3], v[4],
                       missed >> i & 1 ? " ?" : "");
    }
    TLog("Missed: call %#x, primitive code %#x:%s", site, g_prim ? g_prim[7] : 0, text);
}

/* W of a point drawn by the near branch (at NearPlane, not at its depth): such polygons get no depth. */
static int NearBranchW(void)
{
    static int h_last, z_last, w;
    int h = *(volatile int *)PROJ_H;
    if (h != h_last || g_znear != z_last) {      /* a 64-bit division: once, not for every polygon */
        h_last = h;
        z_last = g_znear;
        w = (int)((long long)h * W_ONE / g_znear);
    }
    return w;
}

/* Before the renderer clips a textured polygon: u and v become u * W, v * W (one W for all if a vertex has no depth),
 * and the polygon is clipped to the screen. */
void __cdecl __attribute__((force_align_arg_pointer)) PreClip(ClipList *in, void *out)
{
    unsigned int site = (const unsigned char *)__builtin_return_address(0) - 5 - g_r3;
    unsigned long long began = PStart(), part;
    int phase = Phase(PH_PRECLIP);
    g_premultiplied = 0;
    g_zk = 0.0;
    g_exact.n = g_carpoly = 0;
    if (g_in3d && in->n > 0 && in->n <= 4 && g_ncorr < R3_MAX_POLYS &&
        *(unsigned int *)(g_r3 + R3_BATCH_N) < R3_MAX_POLYS) {
        int ox = *(short *)(g_r3 + R3_OFS_X), oy = *(short *)(g_r3 + R3_OFS_X + 4);
        int w[4] = {0}, seen[4], i, d0 = -1, d1 = -1, missed = 0, ambiguous = 0, known = 0;
        const Record *own[4] = {0};
        unsigned int key[4];
        ClipList *poly, *clipped;
        int car = g_diag;                             /* TEMP diagnostic */
        for (i = 0; car && i < in->n; i++)
            car = CarPoint(DepthKey(in->v[i * 8] - ox, in->v[i * 8 + 1] - oy));
        if (car)
            g_carlog.export[site == 0x1417 ? 0 : site == 0x195A ? 1 : site == 0x1E54 ? 2 : 3]++;
        part = PStart();
        for (i = 0; i < in->n; i++)
            key[i] = DepthKey(in->v[i * 8] - ox, in->v[i * 8 + 1] - oy);
        OwnRecords(g_prim, in->n, key, own);
        for (i = 0; g_diag && i < in->n; i++)
            CountOwn(own[i], key[i]);
        PEnd(P_OWN, part);
        g_carpoly = g_exactcars && AddedByCar(g_prim);
        part = PStart();
        poly = g_nearclip ? NearPolygon(in, own, ox, oy, &d0, &d1, seen, &known) : NULL;
        PEnd(P_NEAR, part);
        if (poly)
            PCount(C_NEAR);
        if (poly) {
            g_carlog.rebuilt += car;
            if (poly->n) g_clipped++;
            else g_behind++;
        } else {
            for (i = 0; i < in->n; i++) {
                /* the table only where nothing better is known (and for the TEMP counters) */
                w[i] = g_diag || (!known && !own[i]) ? DepthGet(key[i]) : 0;
                if (known) {                          /* the depth of this polygon's own point */
                    if (!w[i]) g_resolved++;
                    w[i] = seen[i];
                }
                if (own[i])
                    w[i] = (int)own[i]->w;
                if (w[i] < 0) missed |= 1 << i;
                else if (!w[i]) ambiguous = 1;
            }
            if (missed && g_misslog > 0) {
                g_misslog--;
                LogMissed(in, ox, oy, missed, site);
            }
            if (missed) g_misses++;
            else if (ambiguous) g_ambiguous++;
            else g_hits++;
            if (car) {                                /* TEMP diagnostic */
                if (missed) g_carlog.missed++;
                else if (ambiguous) g_carlog.ambiguous++;
                else {
                    int lo = w[0], hi = w[0];
                    for (i = 1; i < in->n; i++) {
                        if (w[i] < lo) lo = w[i];
                        if (w[i] > hi) hi = w[i];
                    }
                    g_carlog.exact++;
                    if ((double)hi / lo - 1.0 > g_carlog.spread)
                        g_carlog.spread = (double)hi / lo - 1.0;
                }
            }
            if (missed || ambiguous)                  /* affine: one W */
                for (i = 0; i < in->n; i++)
                    w[i] = W_ONE;
            else {
                int wnear = NearBranchW();
                for (i = 0; i < in->n && w[i] < wnear; i++)
                    ;
                if (i == in->n)
                    g_zk = 1.0;
            }
            if (g_carpoly) {
                for (i = 0; i < in->n; i++) {
                    int *v = in->v + i * 8;
                    double view[3] = {0.0, 0.0, 0.0};
                    for (int k = 0; own[i] && k < 3; k++)
                        view[k] = own[i]->view.v[k];
                    ExactVertex(i, v[0], v[1], view, own[i] ? own[i]->view.cx : 0, own[i] ? own[i]->view.cy : 0,
                                ox, oy);
                }
                g_exact.n = in->n;
                g_exact.d0 = in->n == 4 ? 0 : -1;
                g_exact.d1 = in->n == 4 ? 2 : -1;
            }
            Premultiply(in, w);
            FineCellUV(in, w, ox, oy);
            poly = in;
            if (in->n == 4) {                         /* the renderer's two triangles: split from vertex 0 to 2 */
                d0 = 0;
                d1 = 2;
            }
        }
        g_premultiplied = poly->n > 0;
        part = PStart();
        clipped = poly->n ? ScreenClip(poly, d0, d1) : NULL;
        PEnd(P_SCREEN, part);
        if (clipped) {
            poly = clipped;
            g_screen++;
            PCount(C_SCREEN);
        }
        in = poly;
    }
    PEnd(P_PRECLIP, began);
    g_phase = phase;
    ((void (__cdecl *)(ClipList *, void *))(g_r3 + R3_CLIP_Y))(in, out);
}

/* The renderer's draw functions hold their primitive in esi when they call the clipper. */
void PreClipEntry(void);
__asm__(".text\n\t.globl _PreClipEntry\n_PreClipEntry:\n\tmovl %esi, _g_prim\n\tjmp _PreClip\n");

/* Depth buffer (see the top). r_3dfx2.dll: its Glide function pointers and the batch's per-polygon blend mode. */
#define R3_CLIP_X     0x6360u       /* cdecl (in, out): clips in x, after the y clipper */
#define R3_GR_LINE    0xD0A8u
#define R3_GR_POLYGON 0xD0BCu       /* grDrawPolygonVertexList(n, vertices) */
#define R3_GR_ALPHATEST 0xD058u
#define R3_GR_ALPHAREF  0xD05Cu
#define R3_GR_CLEAR   0xD060u
#define R3_GR_COLORMASK 0xD080u
#define R3_GR_DEPTHFUNC 0xD094u
#define R3_GR_DEPTHMODE 0xD098u
#define R3_GR_DEPTHMASK 0xD09Cu
#define R3_GR_ALPHABLEND   0xD04Cu  /* grAlphaBlendFunction, grAlphaCombine, grColorCombine: the mode function's */
#define R3_GR_ALPHACOMBINE 0xD050u
#define R3_GR_COLORCOMBINE 0xD07Cu
#define R3_BATCH_ABR  0x593984u     /* int32 per polygon: its PlayStation blend mode (0 also for opaque ones) */
#define GV_OOZ        0x18u         /* GrVertex: ooz, then a */
#define GV_A          0x1Cu
#define GR_ZBUFFER    1
#define GR_DISABLE    0
#define GR_GREATER    4
#define GR_GEQUAL     6
#define GR_ALWAYS     7
#define OOZ_PER_W     (65535.0 / (8.0 * W_ONE))   /* larger is nearer; 65535 at z 20 */
#define DEPTH_TOLERANCE 1.01f       /* a polygon up to 1% farther than what is there still wins */

typedef void (__stdcall *Gr1)(int);
typedef void (__stdcall *Gr2)(int, int);
typedef void (__stdcall *Gr3)(unsigned int, int, int);
typedef void (__stdcall *Gr4)(int, int, int, int);
typedef void (__stdcall *Gr5)(int, int, int, int, int);
typedef void (__stdcall *GrDraw)(int, void *);
typedef void (__stdcall *GrLine)(void *, void *);
#define GR(type, at)  ((type)*(void **)(g_r3 + (at)))

static float g_ooz[R3_MAX_POLYS][BATCH_VERTS];
static unsigned char g_zn[R3_MAX_POLYS];          /* vertex count of a batch polygon with depth, else 0 */
static int g_zany;                                /* the batch has polygons with depth */
static int g_zon, g_zfunc, g_zmask;               /* the depth buffer is on, and its state */
static int g_zphase;                              /* sampler: the phase the batch began in */

/* Before the renderer clips an untextured polygon: each vertex's W rides through the clippers in its free field. */
void __cdecl __attribute__((force_align_arg_pointer)) PreClipPlain(ClipList *in, void *out)
{
    unsigned long long began = PStart();
    int phase = Phase(PH_PRECLIP);
    g_zk = 0.0;
    if (g_in3d && in->n > 0 && in->n <= 4) {
        int ox = *(short *)(g_r3 + R3_OFS_X), oy = *(short *)(g_r3 + R3_OFS_X + 4);
        int wnear = NearBranchW(), i;
        unsigned int key[4];
        const Record *own[4];
        for (i = 0; i < in->n; i++)
            key[i] = DepthKey(in->v[i * 8] - ox, in->v[i * 8 + 1] - oy);
        OwnRecords(g_prim, in->n, key, own);
        for (i = 0; i < in->n; i++) {
            int *v = in->v + i * 8;
            int w = own[i] ? (int)own[i]->w : DepthGet(key[i]);
            if (g_diag)
                CountOwn(own[i], key[i]);
            if (w <= 0 || w >= wnear)
                break;
            v[2] = w;
        }
        if (i == in->n)
            g_zk = 1.0;
    }
    PEnd(P_PRECLIP, began);
    g_phase = phase;
    ((void (__cdecl *)(ClipList *, void *))(g_r3 + R3_CLIP_Y))(in, out);
}

void PreClipPlainEntry(void);
__asm__(".text\n\t.globl _PreClipPlainEntry\n_PreClipPlainEntry:\n\tmovl %esi, _g_prim\n\tjmp _PreClipPlain\n");

/* After the x clipper: the depths of the polygon about to be appended to the batch. */
void __cdecl __attribute__((force_align_arg_pointer)) PostClip(void *in, ClipList *out)
{
    unsigned int at;
    int i;
    ((void (__cdecl *)(void *, void *))(g_r3 + R3_CLIP_X))(in, out);
    at = *(unsigned int *)(g_r3 + R3_BATCH_N);
    if (at >= R3_MAX_POLYS)
        return;
    g_zn[at] = 0;
    if (g_depthbuf && g_in3d && g_zk > 0.0 && out->n > 0 && out->n <= BATCH_VERTS) {
        for (i = 0; i < out->n && out->v[i * 8 + 2] > 0; i++) {
            double z = out->v[i * 8 + 2] * g_zk * OOZ_PER_W;
            g_ooz[at][i] = z < 65535.0 ? (float)z : 65535.0f;
        }
        if (i == out->n) {
            g_zn[at] = (unsigned char)i;
            g_zany = 1;
            g_depthed++;
        }
    }
    g_zk = 0.0;
}

static void DepthState(int func, int mask)
{
    if (func != g_zfunc) {
        GR(Gr1, R3_GR_DEPTHFUNC)(g_zfunc = func);
        PCount(C_GLSTATE);
    }
    if (mask != g_zmask) {
        GR(Gr1, R3_GR_DEPTHMASK)(g_zmask = mask);
        PCount(C_GLSTATE);
    }
}

/* Depth draws (see the top). Before a batch's first draw: which opaque polygons must write their depth. Polygon i
 * must if a later one, j, could be rejected by it: they overlap on screen with area and somewhere i's depth can be
 * more than DEPTH_TOLERANCE times j's. The batch is walked from its last polygon to its first, the later ones filed by
 * screen tiles. The renderer draws the batch in order (its loop at 0x5037). */
#define ZT_SHIFT      5                 /* tiles of 32 pixels */
#define ZT_W          64
#define ZT_H          48
#define ZT_WORDS      ((R3_MAX_POLYS + 31) / 32)
/* depths are interpolated and rounded: a margin of 0.2% and one step of the 16-bit buffer */
#define ZT_HIDES(hi, lo) ((hi) * 1.002f + 1.0f > (lo) * DEPTH_TOLERANCE)

#define ZT_NEVER      0xFFFF            /* no later polygon needs the depth */

typedef struct { float x0, y0, x1, y1, lo, hi; } ZBox;
static int g_zskip;                     /* INI DepthSkip */
static int g_zplanned;                  /* g_zdue is this batch's */
static unsigned short g_zdue[R3_MAX_POLYS];       /* the first drawing position that needs polygon i's depth written */
static unsigned short g_order[R3_MAX_POLYS];      /* the polygon drawn at each position (see Sorting by texture) */
static int g_sorted;                              /* the batch is drawn in g_order, and g_zbox holds its boxes */
static unsigned int g_drawpos;                    /* the position being drawn, while g_sorted */
static ZBox g_zbox[R3_MAX_POLYS];
/* Each tile: a bit per later drawing position filed in it, its farthest depth, and the lowest word of the bits set up so far
 * (the words are cleared as the batch reaches down to them, so that nothing is cleared for empty tiles) */
static unsigned int g_zbits[ZT_H * ZT_W][ZT_WORDS];
static int g_zlow[ZT_H * ZT_W];
static float g_ztlo[ZT_H * ZT_W];

/* 1 if the two polygons share no area: their vertices lie apart along the normal of one of their edges. Positions are
 * the snapped ones (1/16 pixel), so the products are exact. Two vertices at a time. */
__attribute__((target("sse2"))) static int Apart(const unsigned char *a, int na, const unsigned char *b, int nb)
{
    __m128d x[2][BATCH_VERTS / 2], y[2][BATCH_VERTS / 2];
    int side, e, i, n[2] = {na, nb};
    for (side = 0; side < 2; side++) {
        const unsigned char *p = side ? b : a;
        for (i = 0; i < n[side]; i += 2) {           /* an odd count repeats its last vertex */
            const float *u = (const float *)(p + i * R3_VSTRIDE);
            const float *v = (const float *)(p + (i + 1 < n[side] ? i + 1 : i) * R3_VSTRIDE);
            x[side][i / 2] = _mm_set_pd(v[0], u[0]);
            y[side][i / 2] = _mm_set_pd(v[1], u[1]);
        }
    }
    for (side = 0; side < 2; side++) {
        const unsigned char *p = side ? b : a;
        for (e = 0; e < n[side]; e++) {
            const float *u = (const float *)(p + e * R3_VSTRIDE);
            const float *v = (const float *)(p + (e + 1 < n[side] ? e + 1 : 0) * R3_VSTRIDE);
            double nx = (double)u[1] - v[1], ny = (double)v[0] - u[0];
            __m128d mx, my, lo[2], hi[2];
            int s;
            if (nx == 0.0 && ny == 0.0)
                continue;
            mx = _mm_set1_pd(nx);
            my = _mm_set1_pd(ny);
            for (s = 0; s < 2; s++) {
                lo[s] = _mm_set1_pd(1e300);
                hi[s] = _mm_set1_pd(-1e300);
                for (i = 0; i < (n[s] + 1) / 2; i++) {
                    __m128d d = _mm_add_pd(_mm_mul_pd(mx, x[s][i]), _mm_mul_pd(my, y[s][i]));
                    lo[s] = _mm_min_pd(lo[s], d);
                    hi[s] = _mm_max_pd(hi[s], d);
                }
                lo[s] = _mm_min_sd(lo[s], _mm_unpackhi_pd(lo[s], lo[s]));
                hi[s] = _mm_max_sd(hi[s], _mm_unpackhi_pd(hi[s], hi[s]));
            }
            if (_mm_comile_sd(hi[0], lo[1]) || _mm_comile_sd(hi[1], lo[0]))
                return 1;
        }
    }
    return 0;
}

static int ZTile(float v, int count)
{
    int t = (int)v >> ZT_SHIFT;
    return t < 0 ? 0 : t >= count ? count - 1 : t;
}

/* The first position after p whose polygon could be rejected by the one at p, or ZT_NEVER: the tiles of its box give
 * the later ones that share one, each looked at once, in drawing order. */
static int DepthDue(const unsigned char *batch, int p, int n, int top, int tx0, int ty0, int tx1, int ty1)
{
    static const unsigned int *bits[ZT_H * ZT_W];
    static int low[ZT_H * ZT_W];
    const unsigned char *v = batch + g_order[p] * R3_STRIDE + 4;
    const ZBox *b = &g_zbox[g_order[p]];
    int x, y, k, t, w, first = (p + 1) >> 5, lowest = top + 1;
    for (t = 0, y = ty0; y <= ty1; y++)
        for (x = tx0; x <= tx1; x++) {
            int at = y * ZT_W + x;
            if (g_zlow[at] > top || !ZT_HIDES(b->hi, g_ztlo[at]))
                continue;
            bits[t] = g_zbits[at];
            low[t] = g_zlow[at];
            if (low[t] < lowest)
                lowest = low[t];
            t++;
        }
    for (w = lowest > first ? lowest : first; w <= top; w++) {
        unsigned int m = 0;
        for (k = 0; k < t; k++)
            if (low[k] <= w)
                m |= bits[k][w];
        if (w == (p + 1) >> 5)
            m &= ~0u << ((p + 1) & 31);
        for (; m; m &= m - 1) {
            int q = w * 32 + __builtin_ctz(m), j = g_order[q];
            const ZBox *o = &g_zbox[j];
            if (ZT_HIDES(b->hi, o->lo) && b->x0 < o->x1 && o->x0 < b->x1 && b->y0 < o->y1 && o->y0 < b->y1 &&
                (n < 3 || g_zn[j] < 3 || !Apart(v, n, batch + j * R3_STRIDE + 4, g_zn[j])))
                return q;
        }
    }
    return ZT_NEVER;
}

/* A polygon's box on screen and, with ooz, its depth range. */
static void Box(const unsigned char *v, const float *ooz, int n, ZBox *b)
{
    int k;
    b->x0 = b->y0 = b->lo = 1e30f;
    b->x1 = b->y1 = b->hi = -1e30f;
    for (k = 0; k < n; k++) {
        float px = *(const float *)(v + k * R3_VSTRIDE) - R3_BIAS;
        float py = *(const float *)(v + k * R3_VSTRIDE + 4) - R3_BIAS;
        if (px < b->x0) b->x0 = px;
        if (px > b->x1) b->x1 = px;
        if (py < b->y0) b->y0 = py;
        if (py > b->y1) b->y1 = py;
        if (ooz) {
            if (ooz[k] < b->lo) b->lo = ooz[k];
            if (ooz[k] > b->hi) b->hi = ooz[k];
        }
    }
    if (n < 3) {                                 /* a line covers pixels though its box has no area */
        b->x0 -= 2.0f; b->y0 -= 2.0f; b->x1 += 2.0f; b->y1 += 2.0f;
    }
}

static void DepthPlan(const unsigned char *batch, const int *abr, unsigned int count)
{
    int i, p, x, y, top = count ? (int)(count - 1) >> 5 : 0;
    for (i = 0; i < ZT_H * ZT_W; i++) {
        g_zlow[i] = top + 1;
        g_ztlo[i] = 1e30f;
    }
    if (!g_sorted)
        for (i = 0; i < (int)count; i++)
            g_order[i] = (unsigned short)i;
    for (p = (int)count - 1; p >= 0; p--) {
        i = g_order[p];
        const unsigned char *v = batch + i * R3_STRIDE + 4;
        int n = g_zn[i], tx0, ty0, tx1, ty1, word = p >> 5;
        unsigned int bit = 1u << (p & 31);
        ZBox *b = &g_zbox[i];
        g_zdue[i] = ZT_NEVER;
        if (!n)
            continue;
        if (!g_sorted)
            Box(v, g_ooz[i], n, b);
        tx0 = ZTile(b->x0, ZT_W); tx1 = ZTile(b->x1, ZT_W);
        ty0 = ZTile(b->y0, ZT_H); ty1 = ZTile(b->y1, ZT_H);
        if (!abr[i] && !(*(const float *)(v + GV_A) < 254.0f))           /* opaque: who needs its depth first? */
            g_zdue[i] = (unsigned short)DepthDue(batch, p, n, top, tx0, ty0, tx1, ty1);
        for (y = ty0; y <= ty1; y++)
            for (x = tx0; x <= tx1; x++) {
                int at = y * ZT_W + x;
                while (g_zlow[at] > word)
                    g_zbits[at][--g_zlow[at]] = 0;
                g_zbits[at][word] |= bit;
                if (b->lo < g_ztlo[at])
                    g_ztlo[at] = b->lo;
            }
    }
}

/* The first polygon of a batch that has depths: the buffer is cleared to farthest, the colour left as it is. */
static void DepthStart(void)
{
    g_zon = 1;
    g_zfunc = g_zmask = -1;
    GR(Gr1, R3_GR_DEPTHMODE)(GR_ZBUFFER);
    DepthState(GR_ALWAYS, 1);
    GR(Gr2, R3_GR_COLORMASK)(0, 0);
    GR(Gr3, R3_GR_CLEAR)(0, 0, 0);
    GR(Gr2, R3_GR_COLORMASK)(1, 0);
    GR(Gr1, R3_GR_ALPHAREF)(0);                              /* for the depth draws */
}

static unsigned long long g_batch_began;

/* Renderer state (see the top): what the renderer asked for last, and what is set. */
#define R3_SET_MODE   0x4E20u       /* cdecl (blend mode, textured): colour, alpha and blend functions */
#define R3_GR_TEXSOURCE 0xD1A8u     /* grTexSource(tmu, address, even/odd, info) */

typedef struct { int abr, textured, tmu; unsigned int address, evenodd; void *info; } BatchState;
static BatchState g_want, g_set;
static int g_set_mode, g_set_tex;   /* g_set holds what was set in this batch */
static BatchState g_pstate[R3_MAX_POLYS];          /* what a waiting depth draw is drawn with */
static unsigned short g_zpend[R3_MAX_POLYS];      /* the polygons whose depth draw is waiting */
static unsigned int g_npend;
static int g_zfirst;                /* the first polygon that needs one of them */

/* The mode function's three Glide calls, each left out when it would set what is set: most mode changes change only
 * one or two of them. While only depth is drawn, the blend function is not set (it cannot change the depth test or the
 * alpha test), and the colour combine only when its input changes (texture or vertex colour): the chroma key works on
 * that input, so a textured polygon's depth drawn with the untextured combine would write its transparent texels. */
static int g_cc[5], g_ac[5], g_bf[4];
static int g_have;                  /* bit per function: the above was set in this batch */
static int g_depthonly;
static Gr5 g_real_cc, g_real_ac;
static Gr4 g_real_bf;

static int Unchanged(int *held, int bit, const int *now, int n)
{
    int i, same = g_have & bit;
    for (i = 0; i < n; i++) {
        if (held[i] != now[i])
            same = 0;
        held[i] = now[i];
    }
    g_have |= bit;
    return same;
}

static void __stdcall __attribute__((force_align_arg_pointer)) ColorCombine(int a, int b, int c, int d, int e)
{
    int now[5] = {a, b, c, d, e};
    if ((g_depthonly && (g_have & 1) && g_cc[3] == d) || Unchanged(g_cc, 1, now, 5))
        return;
    PCount(C_GLMODE);
    g_real_cc(a, b, c, d, e);
}

static void __stdcall __attribute__((force_align_arg_pointer)) AlphaCombine(int a, int b, int c, int d, int e)
{
    int now[5] = {a, b, c, d, e};
    if (Unchanged(g_ac, 2, now, 5))
        return;
    PCount(C_GLMODE);
    g_real_ac(a, b, c, d, e);
}

static void __stdcall __attribute__((force_align_arg_pointer)) BlendFunction(int a, int b, int c, int d)
{
    int now[4] = {a, b, c, d};
    if (g_depthonly || Unchanged(g_bf, 4, now, 4))
        return;
    PCount(C_GLMODE);
    g_real_bf(a, b, c, d);
}

/* The renderer's mode function, with its three calls going through the ones above. */
static void SetMode(int abr, int textured)
{
    void **cc = (void **)(g_r3 + R3_GR_COLORCOMBINE), **ac = (void **)(g_r3 + R3_GR_ALPHACOMBINE);
    void **bf = (void **)(g_r3 + R3_GR_ALPHABLEND);
    g_real_cc = (Gr5)*cc;
    g_real_ac = (Gr5)*ac;
    g_real_bf = (Gr4)*bf;
    *cc = (void *)ColorCombine;
    *ac = (void *)AlphaCombine;
    *bf = (void *)BlendFunction;
    ((void (__cdecl *)(int, int))(g_r3 + R3_SET_MODE))(abr, textured);
    *cc = (void *)g_real_cc;
    *ac = (void *)g_real_ac;
    *bf = (void *)g_real_bf;
}

static void ApplyState(const BatchState *s)
{
    if (!g_set_mode || s->abr != g_set.abr || s->textured != g_set.textured) {
        SetMode(s->abr, s->textured);
        g_set.abr = s->abr;
        g_set.textured = s->textured;
        g_set_mode = 1;
    }
    if (s->textured && (!g_set_tex || s->address != g_set.address || s->info != g_set.info || s->tmu != g_set.tmu ||
                        s->evenodd != g_set.evenodd)) {
        GR(void (__stdcall *)(int, unsigned int, unsigned int, void *), R3_GR_TEXSOURCE)(s->tmu, s->address,
                                                                                       s->evenodd, s->info);
        PCount(C_GLTEX);
        g_set.tmu = s->tmu;
        g_set.address = s->address;
        g_set.evenodd = s->evenodd;
        g_set.info = s->info;
        g_set_tex = 1;
    }
}

/* In place of the batch loop's two calls of the renderer's mode function. */
void __cdecl __attribute__((force_align_arg_pointer)) BatchMode(int abr, int textured)
{
    g_want.abr = abr;
    g_want.textured = textured;
    if (!textured)
        ApplyState(&g_want);                                 /* a textured one's: with its texture */
}

/* In place of the batch loop's grTexSource, after BatchMode. */
void __stdcall __attribute__((force_align_arg_pointer)) BatchTexture(int tmu, unsigned int address,
                                                                     unsigned int evenodd, void *info)
{
    g_want.tmu = tmu;
    g_want.address = address;
    g_want.evenodd = evenodd;
    g_want.info = info;
    ApplyState(&g_want);
}

static void DrawBatch(unsigned char *v, int n, int line)
{
    PCount(C_GLDRAW);
    if (line)
        GR(GrLine, R3_GR_LINE)(v, v + R3_VSTRIDE);
    else
        GR(GrDraw, R3_GR_POLYGON)(n, v);
}

static void SetOoz(unsigned char *v, const float *ooz, int n, float scale)
{
    int i;
    for (i = 0; i < n; i++)
        *(float *)(v + i * R3_VSTRIDE + GV_OOZ) = ooz[i] * scale;
}

/* The waiting depth draws, all at once: depth only, each with its own texture for the alpha test. */
static void DepthFlush(void)
{
    unsigned long long began = PStart();
    unsigned int k;
    int pass, textured, phase = Phase(PH_ZPASS);
    PCount(C_ZFLUSH);
    DepthState(GR_GEQUAL, 1);
    GR(Gr2, R3_GR_COLORMASK)(0, 0);
    GR(Gr1, R3_GR_ALPHATEST)(GR_GREATER);                    /* invisible texels write no depth */
    g_depthonly = 1;
    /* depth keeps the nearest, so any order: those for the combine input that is set first, to change it once at most */
    textured = g_set_mode && g_set.textured;
    for (pass = 0; pass < 2; pass++, textured = !textured)
        for (k = 0; k < g_npend; k++) {
            unsigned int at = g_zpend[k];
            unsigned char *v = g_r3 + R3_BATCH + at * R3_STRIDE + 4;
            if (g_pstate[at].textured != textured)
                continue;
            ApplyState(&g_pstate[at]);
            SetOoz(v, g_ooz[at], g_zn[at], 1.0f);
            DrawBatch(v, g_zn[at], g_zn[at] == 2);
        }
    g_depthonly = 0;
    GR(Gr1, R3_GR_ALPHATEST)(GR_ALWAYS);
    GR(Gr2, R3_GR_COLORMASK)(1, 0);
    if (g_profile)
        g_pc[C_GLSTATE] += 4;                                /* colour mask and alpha test, off and back */
    g_set_mode = 0;                                          /* the blend function was not followed */
    ApplyState(&g_want);                                     /* the polygon about to be drawn */
    g_npend = 0;
    g_zfirst = ZT_NEVER;
    PEnd(P_ZPASS, began);
    g_phase = phase;
}

static void DrawWithDepth(unsigned char *v, int n, int line)
{
    unsigned int at = (unsigned int)(v - (g_r3 + R3_BATCH + 4)) / R3_STRIDE;
    unsigned long long began;
    if (!g_zany) {
        DrawBatch(v, n, line);
        return;
    }
    if (!g_zon) {
        unsigned int count = *(unsigned int *)(g_r3 + R3_BATCH_N);
        g_batch_began = began = PStart();
        g_zphase = Phase(PH_BATCH);
        DepthStart();
        PEnd(P_ZCLEAR, began);
        g_npend = 0;
        g_zfirst = ZT_NEVER;
        g_zplanned = g_zskip && count <= R3_MAX_POLYS;
        if (g_zplanned) {
            began = PStart();
            g_phase = PH_ZPLAN;
            DepthPlan(g_r3 + R3_BATCH, (const int *)(g_r3 + R3_BATCH_ABR), count);
            g_phase = PH_BATCH;
            PEnd(P_ZPLAN, began);
        }
    }
    if (at >= R3_MAX_POLYS || g_zn[at] != n) {
        DepthState(GR_ALWAYS, 0);
        DrawBatch(v, n, line);
        return;
    }
    if (g_npend && (int)(g_sorted ? g_drawpos : at) >= g_zfirst)
        DepthFlush();
    PCount(C_ZDRAW);
    SetOoz(v, g_ooz[at], n, DEPTH_TOLERANCE);
    DepthState(GR_GEQUAL, 0);
    DrawBatch(v, n, line);
    if (((const int *)(g_r3 + R3_BATCH_ABR))[at] || *(const float *)(v + GV_A) < 254.0f)
        return;                                              /* semi-transparent: tested only */
    if (g_zplanned) {
        if (g_zdue[at] == ZT_NEVER) {
            PCount(C_ZSKIP);
            return;                                          /* nothing drawn later can fail against it */
        }
        PCount(C_ZWRITE);
        g_pstate[at] = g_want;
        g_zpend[g_npend++] = (unsigned short)at;
        if (g_zdue[at] < g_zfirst)
            g_zfirst = g_zdue[at];
        return;
    }
    PCount(C_ZWRITE);
    began = PStart();
    SetOoz(v, g_ooz[at], n, 1.0f);
    DepthState(GR_GEQUAL, 1);
    GR(Gr2, R3_GR_COLORMASK)(0, 0);
    GR(Gr1, R3_GR_ALPHATEST)(GR_GREATER);                    /* invisible texels write no depth */
    DrawBatch(v, n, line);
    GR(Gr1, R3_GR_ALPHATEST)(GR_ALWAYS);
    GR(Gr2, R3_GR_COLORMASK)(1, 0);
    PEnd(P_ZPASS, began);
}

void __stdcall __attribute__((force_align_arg_pointer)) DepthPolygon(int n, unsigned char *v)
{
    DrawWithDepth(v, n, 0);
}

void __stdcall __attribute__((force_align_arg_pointer)) DepthLine(unsigned char *a, unsigned char *b)
{
    (void)b;                                                 /* the next vertex */
    DrawWithDepth(a, 2, 1);
}

/* Sorting by texture (see the top). */
#define SORT_RUNS     24                /* runs looked back over */
#define SORT_CHECKS   96                /* polygons looked at for one move */
#define SORT_KEYS     1024              /* slots of the latest run of each state */
#define SORT_DEPTH    1                 /* polygon flags: in the depth buffer */
#define SORT_OPAQUE   2                 /* and fully opaque there */
/* a polygon nearer than another by this much everywhere wins in either order (see DrawWithDepth and ZT_HIDES) */
#define SORT_CLEARS(near_lo, far_hi) ((near_lo) > (far_hi) * DEPTH_TOLERANCE * 1.002f + 1.0f)
#define R3_BATCH_TEX  (R3_BATCH_ABR + R3_MAX_POLYS * 4)  /* int32 per polygon: texture, R3_UNTEXTURED none */
#define R3_TEXTURES   0x5AF13Cu     /* 32 bytes per texture: address, tmu, GrTexInfo */
#define R3_UNTEXTURED 0x63

typedef struct { unsigned int key; unsigned short head, tail; ZBox box; } Run;
static int g_sort;                              /* INI SortByTexture */
static unsigned char g_sflag[R3_MAX_POLYS], g_sn[R3_MAX_POLYS];
static unsigned short g_snext[R3_MAX_POLYS];      /* the next polygon of its run */
static Run g_run[R3_MAX_POLYS];

static inline int BoxesApart(const ZBox *a, const ZBox *b)
{
    return a->x1 <= b->x0 || b->x1 <= a->x0 || a->y1 <= b->y0 || b->y1 <= a->y0;
}

/* 1 if drawing polygon i before polygon j, which the game draws first, gives the same pixels */
static int Commutes(const unsigned char *batch, int i, int j)
{
    const ZBox *a = &g_zbox[i], *b = &g_zbox[j];
    if (BoxesApart(a, b))
        return 1;
    if (g_sflag[i] & g_sflag[j] & SORT_DEPTH) {
        if ((g_sflag[i] & SORT_OPAQUE) && SORT_CLEARS(a->lo, b->hi))
            return 1;
        if ((g_sflag[j] & SORT_OPAQUE) && SORT_CLEARS(b->lo, a->hi))
            return 1;
    }
    return g_sn[i] >= 3 && g_sn[j] >= 3 &&
           Apart(batch + i * R3_STRIDE + 4, g_sn[i], batch + j * R3_STRIDE + 4, g_sn[j]);
}

/* 1 if polygon i can move before every polygon of the runs after "run" */
static int MayJoin(const unsigned char *batch, int i, int run, int runs)
{
    int r, j, checks = SORT_CHECKS;
    if (runs - 1 - run > SORT_RUNS)
        return 0;
    for (r = runs - 1; r > run; r--) {
        if (BoxesApart(&g_zbox[i], &g_run[r].box))
            continue;
        for (j = g_run[r].head; j != 0xFFFF; j = g_snext[j])
            if (--checks < 0 || !Commutes(batch, i, j))
                return 0;
    }
    return 1;
}

/* The order the batch is drawn in: g_order. */
static void SortBatch(const unsigned char *batch, const int *abr, const int *tex, int count)
{
    static unsigned short last[SORT_KEYS];       /* the latest run of each slot's state (checked, never cleared) */
    int i, k, r, runs = 0, pos = 0;
    int held = -1;
    for (i = 0; i < count; i++) {
        const unsigned char *poly = batch + i * R3_STRIDE, *v = poly + 4;
        int n = *(const short *)poly, flags = 0;
        unsigned int key, slot;
        ZBox *b = &g_zbox[i];
        Run *run;
        if (g_zany && g_zn[i] && g_zn[i] == n)
            flags = SORT_DEPTH;
        else
            g_zn[i] = 0;                        /* drawn without depth either way */
        if (n >= 1 && n <= BATCH_VERTS) {
            Box(v, flags ? g_ooz[i] : NULL, n, b);
        } else {                                /* not expected: nothing moves across it */
            b->x0 = b->y0 = -1e30f;
            b->x1 = b->y1 = 1e30f;
            n = 0;
        }
        if (flags && !abr[i]) {
            for (k = 0; k < n && *(const float *)(v + k * R3_VSTRIDE + GV_A) >= 255.0f; k++)
                ;
            if (k == n)
                flags |= SORT_OPAQUE;
        }
        g_sflag[i] = (unsigned char)flags;
        g_sn[i] = (unsigned char)n;
        g_snext[i] = 0xFFFF;
        key = (unsigned int)tex[i] << 3 | (abr[i] & 3) << 1 | (flags & SORT_DEPTH);
        if (g_profile && tex[i] != R3_UNTEXTURED && tex[i] != held) {
            held = tex[i];
            g_pc[C_TEXIN]++;                    /* texture changes of the game's order */
        }
        slot = key & (SORT_KEYS - 1);
        r = last[slot];
        if (r < runs && g_run[r].key == key && (r == runs - 1 || MayJoin(batch, i, r, runs))) {
            run = &g_run[r];
            g_snext[run->tail] = (unsigned short)i;
            run->tail = (unsigned short)i;
            if (b->x0 < run->box.x0) run->box.x0 = b->x0;
            if (b->y0 < run->box.y0) run->box.y0 = b->y0;
            if (b->x1 > run->box.x1) run->box.x1 = b->x1;
            if (b->y1 > run->box.y1) run->box.y1 = b->y1;
        } else {
            last[slot] = (unsigned short)runs;
            run = &g_run[runs++];
            run->key = key;
            run->head = run->tail = (unsigned short)i;
            run->box = *b;
        }
    }
    for (r = 0; r < runs; r++)
        for (i = g_run[r].head; i != 0xFFFF; i = g_snext[i])
            g_order[pos++] = (unsigned short)i;
}

/* In place of the renderer's batch loop (0x5037..0x50B0): the same calls, through the state hooks, in the sorted order.
 * Returns what the loop summed: the vertices. */
int __cdecl __attribute__((force_align_arg_pointer)) SortedBatch(void)
{
    unsigned char *batch = g_r3 + R3_BATCH;
    const int *abr = (const int *)(g_r3 + R3_BATCH_ABR), *tex = (const int *)(g_r3 + R3_BATCH_TEX);
    int count = *(int *)(g_r3 + R3_BATCH_N), p, sum = 0;
    if (count <= 0)
        return 0;
    g_sorted = g_sort && count <= R3_MAX_POLYS;
    if (g_sorted) {
        unsigned long long began = PStart();
        SortBatch(batch, abr, tex, count);
        PEnd(P_SORT, began);
    }
    for (p = 0; p < count; p++) {
        int i = g_sorted ? g_order[p] : p;
        unsigned char *poly = batch + i * R3_STRIDE, *v = poly + 4;
        int n = *(short *)poly;
        g_drawpos = (unsigned int)p;
        if (tex[i] == R3_UNTEXTURED) {
            BatchMode(abr[i], 0);
        } else {
            const unsigned int *t = (const unsigned int *)(g_r3 + R3_TEXTURES + tex[i] * 32);
            BatchMode(abr[i], 1);
            BatchTexture((int)t[1], t[0], 3, (void *)(t + 2));
        }
        DrawWithDepth(v, n, n == 2);
        sum += n;
    }
    return sum;
}

/* In place of the store that empties the batch once it is drawn. */
void __cdecl __attribute__((force_align_arg_pointer)) DepthEnd(void)
{
    if (g_profile)
        g_pc[C_POLYS] += *(unsigned int *)(g_r3 + R3_BATCH_N);
    if (g_zon) {
        PEnd(P_BATCH, g_batch_began);
        g_phase = g_zphase;
        DepthState(GR_ALWAYS, 1);
        GR(Gr1, R3_GR_DEPTHMODE)(GR_DISABLE);
        g_zon = 0;
    }
    g_zany = 0;
    g_set_mode = g_set_tex = 0;                              /* other code sets these between batches */
    g_have = 0;
    memset(g_zn, 0, sizeof g_zn);
    *(unsigned int *)(g_r3 + R3_BATCH_N) = 0;
}

/* A call to "to" over len bytes of the renderer's code, padded with nops. */
static int PatchCall(unsigned char *at, const void *to, int len)
{
    unsigned char code[10];
    int rel = (int)((UINT_PTR)to - ((UINT_PTR)at + 5));
    DWORD old;
    if (!VirtualProtect(at, len, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memset(code, 0x90, sizeof code);
    code[0] = 0xE8;
    memcpy(code + 1, &rel, 4);
    memcpy(at, code, len);
    VirtualProtect(at, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, len);
    return 1;
}

/* The batch loop from its first instruction on: the vertex sum where the loop leaves it, then on to the reset. */
static int HookLoop(unsigned char *at)
{
    unsigned char code[11] = {0xE8, 0, 0, 0, 0, 0x89, 0x44, 0x24, 0x10, 0xEB, 0};
    int rel = (int)((UINT_PTR)SortedBatch - ((UINT_PTR)at + 5));
    DWORD old;
    if (!VirtualProtect(at, sizeof code, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel, 4);
    code[10] = (unsigned char)(0x50B2 - (0x502D + sizeof code));
    memcpy(at, code, sizeof code);
    VirtualProtect(at, sizeof code, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof code);
    return 1;
}

/* The six untextured clip calls, the ten x clip calls and RenderScene's two draws, three state calls and batch reset.
 * All or nothing. With SortByTexture the loop around the draws and state calls is replaced too. */
static int HookDepth(unsigned char *b)
{
    static const unsigned int clipy[6] = {0x27AF, 0x2B04, 0x2DAC, 0x3EAF, 0x4204, 0x456C};
    static const unsigned int clipx[10] = {0x1429, 0x196C, 0x1E66, 0x240F, 0x27C1, 0x2B16, 0x2DBE, 0x3EC1, 0x4216,
                                           0x457E};
    static const unsigned int fn[8] = {R3_GR_ALPHATEST, R3_GR_ALPHAREF, R3_GR_CLEAR, R3_GR_COLORMASK,
                                       R3_GR_DEPTHFUNC, R3_GR_DEPTHMODE, R3_GR_DEPTHMASK, R3_GR_TEXSOURCE};
    static const unsigned int mode[2] = {0x5047, 0x5059};
    unsigned char *line = b + 0x508C, *poly = b + 0x5096, *reset = b + 0x50B2;
    unsigned int base = (unsigned int)(UINT_PTR)b, i;
    for (i = 0; i < 6; i++)
        if (b[clipy[i]] != 0xE8 || clipy[i] + 5 + *(int *)(b + clipy[i] + 1) != R3_CLIP_Y)
            return 0;
    for (i = 0; i < 10; i++)
        if (b[clipx[i]] != 0xE8 || clipx[i] + 5 + *(int *)(b + clipx[i] + 1) != R3_CLIP_X)
            return 0;
    for (i = 0; i < 2; i++)
        if (b[mode[i]] != 0xE8 || mode[i] + 5 + *(int *)(b + mode[i] + 1) != R3_SET_MODE)
            return 0;
    if (b[0x5078] != 0xFF || b[0x5079] != 0x15 || *(unsigned int *)(b + 0x507A) != base + R3_GR_TEXSOURCE)
        return 0;
    for (i = 0; i < 8; i++)
        if (!*(void **)(b + fn[i]))
            return 0;
    if (line[0] != 0xFF || line[1] != 0x15 || *(unsigned int *)(line + 2) != base + R3_GR_LINE ||
        poly[0] != 0xFF || poly[1] != 0x15 || *(unsigned int *)(poly + 2) != base + R3_GR_POLYGON ||
        reset[0] != 0xC7 || reset[1] != 0x05 || *(unsigned int *)(reset + 2) != base + R3_BATCH_N ||
        *(unsigned int *)(reset + 6) != 0)
        return 0;
    /* the reset first, then what records, then the draws: a half-hooked renderer draws as before */
    if (!PatchCall(reset, (const void *)DepthEnd, 10))
        return 0;
    for (i = 0; i < 10; i++)
        if (!HookCall(base + clipx[i], base + R3_CLIP_X, (const void *)PostClip))
            return 0;
    for (i = 0; i < 6; i++)
        if (!HookCall(base + clipy[i], base + R3_CLIP_Y, (const void *)PreClipPlainEntry))
            return 0;
    /* the state hooks together (they were checked above), then the draws, which record what was asked for */
    if (!PatchCall(b + 0x5078, (const void *)BatchTexture, 6))
        return 0;
    for (i = 0; i < 2; i++)
        if (!HookCall(base + mode[i], base + R3_SET_MODE, (const void *)BatchMode))
            return 0;
    if (!PatchCall(line, (const void *)DepthLine, 6) || !PatchCall(poly, (const void *)DepthPolygon, 6))
        return 0;
    {                                /* also with SortByTexture = off: it can be switched on while running */
        /* mov ebx, batch; mov esi, blend modes; mov ebp, [esi + textures] */
        static const unsigned char movs[] = {0xBB, 0xBE, 0x8B, 0xAE};
        if (b[0x502D] != movs[0] || *(unsigned int *)(b + 0x502E) != base + R3_BATCH + 4 || b[0x5032] != movs[1] ||
            *(unsigned int *)(b + 0x5033) != base + R3_BATCH_ABR || b[0x5037] != movs[2] || b[0x5038] != movs[3] ||
            *(unsigned int *)(b + 0x5039) != R3_BATCH_TEX - R3_BATCH_ABR || b[0x5061] != 0x8D ||
            *(unsigned int *)(b + 0x5069) != base + R3_TEXTURES || !HookLoop(b + 0x502D))
            Log("Sorting by texture: r_3dfx2.dll not as expected, the game's order as before");
    }
    return 1;
}

/* In place of the renderer's UV shrink: a polygon holding u * W, v * W is inset already, and only the clipped
 * vertices' W are kept for the batch polygon. */
void __cdecl __attribute__((force_align_arg_pointer)) Shrink(int n)
{
    const int *v = (const int *)(g_r3 + R3_CLIPPED);
    Corrected *c;
    int i, cell = g_in3d && g_cells && IsCell(g_prim);
    if (cell) g_ncells++;                                /* its u, v already follow the inset parent */
    if (!g_premultiplied || n <= 0 || n > BATCH_VERTS) {
        if (!cell)
            ((void (__cdecl *)(int))(g_r3 + R3_SHRINK))(n);
        return;
    }
    g_premultiplied = 0;
    c = &g_corr[g_ncorr++];
    c->poly = (unsigned short)*(unsigned int *)(g_r3 + R3_BATCH_N);
    c->n = (unsigned short)n;
    for (i = 0; i < n; i++)
        c->w[i] = v[i * 8 + 2] > 0 ? v[i * 8 + 2] : 1;
    c->exact = g_exact.n > 0;
    if (!c->exact)
        return;
    g_carlog.smooth++;
    for (i = 0; i < n; i++) {
        ExactDelta(v[i * 8], v[i * 8 + 1], &c->dx[i], &c->dy[i]);
        if (fabs(c->dx[i]) > g_carlog.moved) g_carlog.moved = fabs(c->dx[i]);
        if (fabs(c->dy[i]) > g_carlog.moved) g_carlog.moved = fabs(c->dy[i]);
    }
}

/* After the walk, while the scale is still the 3D's: the batch polygons hold s = u * W; Glide wants s = u * oow, with
 * oow <= 1. A car's vertices also move to their exact screen positions (x, y at GrVertex +0, +4). */
static void FinishPerspective(unsigned char *b)
{
    double sx = *(double *)(b + R3_SCALE_X), sy = *(double *)(b + R3_SCALE_Y);
    unsigned int i;
    int j;
    for (i = 0; i < g_ncorr; i++) {
        const Corrected *c = &g_corr[i];
        unsigned char *poly = b + R3_BATCH + c->poly * R3_STRIDE;
        float scale;
        int top = 1;
        if (c->poly >= *(unsigned int *)(b + R3_BATCH_N) || *(short *)poly != (short)c->n)
            continue;
        for (j = 0; j < c->n; j++)
            if (c->w[j] > top)
                top = c->w[j];
        scale = 1.0f / (float)top;
        for (j = 0; j < c->n; j++) {
            unsigned char *gv = poly + 4 + j * R3_VSTRIDE;
            float oow = (float)c->w[j] * scale;
            *(float *)(gv + GV_SOW) *= scale;
            *(float *)(gv + GV_TOW) *= scale;
            *(float *)(gv + GV_OOW) = oow;
            *(float *)(gv + GV_OOW0) = oow;
            if (c->exact) {
                *(float *)gv = (float)(*(float *)gv + c->dx[j] * sx);
                *(float *)(gv + 4) = (float)(*(float *)(gv + 4) + c->dy[j] * sy);
            }
        }
    }
}

/* Hook the renderer, loaded late (and again if it is reloaded). All eight calls or none. */
static int HookRenderer(unsigned char *b)
{
    static const unsigned int clip[4] = {0x1417, 0x195A, 0x1E54, 0x23FD}, shrink[4] = {0x1439, 0x197C, 0x1E76, 0x241F};
    static unsigned char *refused;
    unsigned int base = (unsigned int)(UINT_PTR)b, i;
    g_r3 = b;
    if (b == refused)
        return 0;
    if (base + clip[0] + 5 + *(int *)(b + clip[0] + 1) == (unsigned int)(UINT_PTR)PreClipEntry)
        return 1;
    for (i = 0; i < 4; i++)
        if (b[clip[i]] != 0xE8 || clip[i] + 5 + *(int *)(b + clip[i] + 1) != R3_CLIP_Y ||
            b[shrink[i]] != 0xE8 || shrink[i] + 5 + *(int *)(b + shrink[i] + 1) != R3_SHRINK)
            break;
    if (i == 4)
        for (i = 0; i < 4; i++)
            if (!HookCall(base + clip[i], base + R3_CLIP_Y, (const void *)PreClipEntry) ||
                !HookCall(base + shrink[i], base + R3_SHRINK, (const void *)Shrink))
                break;
    if (i != 4) {      /* a half-hooked renderer stays correct: PreClip and Shrink pass through outside g_in3d */
        refused = b;
        Log("Perspective correction: r_3dfx2.dll not as expected, textures left affine");
        return 0;
    }
    Log("Perspective correction: 8 calls hooked in r_3dfx2.dll");
    /* also with DepthBuffer = off (no polygon gets a depth then), so that it can be switched on while running */
    Log(HookDepth(b) ? "Depth buffer: 22 places hooked in r_3dfx2.dll"
                     : "Depth buffer: r_3dfx2.dll not as expected, painter's order as before");
    return 1;
}

/* TEMP diagnostic: one line per second while cars are drawn, for the first 120. */
static void LogCars(void)
{
    static DWORD since;
    static int lines;
    DWORD now = GetTickCount();
    if (lines >= 120 || !(g_carlog.exact + g_carlog.missed + g_carlog.ambiguous + g_carlog.rebuilt))
        return;
    if (!since)
        since = now;
    else if (now - since >= 1000) {
        lines++;
        since = now;
        TLog("TEMP car polygons, second %d: GT3 %u, GT4 %u, FT3 %u, FT4 %u: %u exact, %u missed, %u ambiguous, "
            "%u near-clipped; W differs within one polygon by up to %.1f%%; wheel matrices drawn/game length "
            "%.4f..%.4f, game skew %.4f; %u at exact positions (moved up to %.2f subpixels)", lines,
            g_carlog.export[0], g_carlog.export[1], g_carlog.export[2], g_carlog.export[3], g_carlog.exact,
            g_carlog.missed, g_carlog.ambiguous, g_carlog.rebuilt, g_carlog.spread * 100.0, g_carlog.len_lo,
            g_carlog.len_hi, g_carlog.skew, g_carlog.smooth, g_carlog.moved);
        memset(&g_carlog, 0, sizeof g_carlog);
        g_carlog.len_lo = 1e9;
    }
}

/* For the first 120 seconds of 3D, one line per second. */
static void LogPerspective(void)
{
    static DWORD since;
    static int lines;
    DWORD now = GetTickCount();
    if (lines >= 120 || (!since && !(g_hits + g_misses + g_ambiguous + g_clipped + g_behind)))
        return;
    if (!since)
        since = now;
    else if (now - since >= 1000) {
        lines++;
        since = now;
        TLog("Perspective correction, second %d: %u polygons corrected, %u missed, %u ambiguous, %u cells, "
            "%u near-clipped, %u behind the near plane, %u screen-clipped, %u shared screen points told apart, "
            "%u with depth; vertices: %u from their polygon's own projection (%u of them shared their screen point "
            "with another depth), %u by screen point", lines,
            g_hits, g_misses, g_ambiguous, g_ncells, g_clipped, g_behind, g_screen, g_resolved, g_depthed,
            g_own, g_shared, g_screenonly);
        g_own = g_shared = g_screenonly = 0;
        g_hits = g_misses = g_ambiguous = g_ncells = g_clipped = g_behind = g_screen = g_resolved = g_depthed = 0;
        if (lines == 3)                                  /* TEMP */
            g_misslog = 32;
    }
}

/* Field of view (see the top). */
static double g_zoom = 1.0;         /* narrower than the screen's view: the drawn 3D's zoom */
static double g_widen = 1.0;        /* wider: the tangent of the half angle over that of the screen's view */
static int g_wide;                  /* the wide screen patch is in, its shape g_k */
static int g_fov_can_widen;
static int g_hx_base, g_hy_base;    /* g_hx, g_hy of the screen's view */

/* The tangent of the half angle Hor+ shows: 1 at 4:3 (90 degrees). */
static double FovOpen(void) { return g_wide ? g_k : 1.0; }

static double FovNatural(void) { return atan(FovOpen()) * 360.0 / 3.14159265358979; }

/* FOVDEF-BEGIN */
/* The menu's value for the screen's own view: its angle on the nearest step of 5. */
static int FovDefaultOf(double natural) { return (int)((natural + 2.5) / 5.0) * 5; }
/* FOVDEF-END */

static void SetFov(int fov, int log)
{
    double t, open = FovOpen();
    int def = FovDefaultOf(FovNatural());
    if (fov > 0)
        fov = fov < 60 ? 60 : fov > 170 ? 170 : fov;
    if (fov <= 0 || fov == def || (!g_fov_can_widen && fov > FovNatural()))
        fov = 0;
    g_fov = fov;
    t = fov ? tan(fov * 3.14159265358979 / 360.0) : open;
    g_zoom = open > t ? open / t : 1.0;
    g_widen = t > open ? t / open : 1.0;
    if (log)
        Log("Field of view: %.0f degrees horizontally (%s; the screen's own view is %.0f), projection x%.3f, zoom x%.3f",
            atan(t) * 360.0 / 3.14159265358979, fov ? "INI" : "auto", FovNatural(), 1.0 / g_widen, g_zoom);
}

/* FieldOfView (auto or degrees), or the older MaxFOV, which only narrowed (170 was no limit). */
static int ReadFov(void)
{
    char v[32];
    int f;
    GetPrivateProfileStringA("BuggyTweaks", "FieldOfView", "", v, sizeof v, g_ini);
    if (v[0])
        return atoi(v) > 0 ? atoi(v) : 0;      /* "auto" is 0 */
    f = (int)GetPrivateProfileIntA("BuggyTweaks", "MaxFOV", 0, g_ini);
    return f > 0 && f < 170 && f < FovNatural() ? f : 0;
}

/* The projection distances of the widened view (on), or of the screen's own. */
static void FovProjection(int on)
{
    double w = on ? g_widen : 1.0;
    if (!g_hx_base)
        return;
    g_hx = (int)(g_hx_base / w + 0.5);
    g_hy = (int)(g_hy_base / w + 0.5);
}

void __cdecl __attribute__((force_align_arg_pointer)) DrawOTag3D(void *ot)
{
    unsigned char *b = (unsigned char *)GetModuleHandleA("r_3dfx2.dll");
    double *scale[2], old_scale[2];
    short *ofs[2], old_ofs[2];
    int *clip[4], old_clip[4];
    int i;
    unsigned long long began = PStart(), part;
    int phase, hx = g_hx, hy = g_hy;
    if (g_hide_draw && !g_in_between) {   /* a step that is not shown */
        g_phase = PH_LOGIC;
        return;
    }
    if (!b) {
        ((void (__cdecl *)(void *))DRAW_OTAG)(ot);
        return;
    }
    FovProjection(1);                     /* exact cars and near clipping project again */
    scale[0] = (double *)(b + R3_SCALE_X);
    scale[1] = (double *)(b + R3_SCALE_Y);
    ofs[0] = (short *)(b + R3_OFS_X);
    ofs[1] = (short *)(b + R3_OFS_X + 4);
    clip[0] = (int *)(b + R3_CLIP_MIN);
    clip[1] = (int *)(b + R3_CLIP_MIN + 4);
    clip[2] = (int *)(b + R3_CLIP_MAX);
    clip[3] = (int *)(b + R3_CLIP_MAX + 4);
    for (i = 0; i < 2; i++) {             /* out = (x + ofs) * scale: zoomed, ((x - c) * z + c + ofs) * scale */
        int c = *(volatile int *)(i ? CENTRE_Y : CENTRE_X);
        old_scale[i] = *scale[i];
        old_ofs[i] = *ofs[i];
        *scale[i] = old_scale[i] * g_zoom / SUBPIXEL;
        *ofs[i] = (short)floor((c + old_ofs[i] * SUBPIXEL) / g_zoom - c + 0.5);
    }
    for (i = 0; i < 4; i++) {             /* the clip rectangle is in x + ofs units too */
        old_clip[i] = *clip[i];
        g_clip[i] = (int)floor(old_clip[i] * SUBPIXEL / g_zoom + 0.5);
        *clip[i] = g_clip[i];
    }
    g_ncorr = 0;
    g_in3d = g_persp && HookRenderer(b);
    g_cells_ready = g_cells && g_in3d;
    if (g_in3d)                           /* points clipped onto the edges stay inside: passed on unchanged */
        for (i = 0; i < 4; i++)
            *clip[i] += i < 2 ? -1 : 1;
    part = PStart();
    phase = Phase(PH_WALK);
    ((void (__cdecl *)(void *))DRAW_OTAG)(ot);
    PEnd(P_WALK, part);
    if (g_in3d) {
        g_in3d = g_premultiplied = 0;
        part = PStart();
        FinishPerspective(b);
        PEnd(P_FINISH, part);
        if (g_diag) {
            LogPerspective();
            LogCars();
        }
    }
    for (i = 0; i < 2; i++) {
        *scale[i] = old_scale[i];
        *ofs[i] = old_ofs[i];
    }
    for (i = 0; i < 4; i++)
        *clip[i] = old_clip[i];
    g_hx = hx;
    g_hy = hy;
    PEnd(P_DRAW3D, began);
    /* the step's own frame: the game goes on with its 2D list and the logic */
    g_phase = g_in_between ? phase : PH_LOGIC;
}

/* Steady camera. Every frame FUN_00407F8E runs the logic, updates the cameras (FUN_0046BDD0 at 0x40A68F, 0x40A6AF),
 * builds the drawing lists from them (sky 0x40A6C0, then world, effects and HUD) and joins at 0x40A8B1. A paused
 * frame skips the update and enters at the sky too, so both ends are on every path.
 * Camera struct: +0 view and its type, +0x1C position (3 int32, 4096 = one world unit), +0x28 rotation matrix (9
 * int16, 4096 = 1), +0x48 its transpose, +0x68 the transpose with the y row scaled for the screen. */
#define CAM_FIRST     0x008B1334u
#define CAM_NEXT      0x89CCu           /* the second player's camera follows (split screen) */
#define CAM_SPLIT     0x00AE3A78u       /* not 0: two cameras */
#define CAM_VIEW      0x00u
#define CAM_POS       0x1Cu
#define SKY_CALL      0x0040A6C0u
#define SKY_DRAW      0x004273A0u       /* cdecl (camera) */
#define DRAWN_CALL    0x0040A8B1u
#define DRAWN_NEXT    0x00453AC1u       /* cdecl () */
#define CUT_MOVE      (512 * 4096)      /* a camera moving more than this in one frame has jumped */
#define CUT_TURN      512               /* or turning more (about 7 degrees): fast turns stay far below */
#define HOLD_TURN     2                 /* drawn matrix entries trail the mean by at most 1 unit */
#define HOLD_MOVE     (1024 * 2)        /* and positions by at most 1/4 world unit: the camera's slow sway at rest
                                         * stays inside it, so the picture stands still, and when the camera moves the
                                         * drawn one follows at that distance without any step */
#define STILL_POSES   4             /* close together over this many frames: their mean, else that of the last two */
#define STILL_MOVE    4096          /* positions within one world unit */
#define STILL_TURN    16            /* and matrix entries within this (about a quarter of a degree) */

/* 1 if the value of this frame and those of the frames before lie within "range". */
static int Still(int now, const int *before, int range)
{
    int lo = now, hi = now, i;
    for (i = 0; i < STILL_POSES - 1; i++) {
        if (before[i] < lo) lo = before[i];
        if (before[i] > hi) hi = before[i];
    }
    return (long long)hi - lo <= range;
}

/* Twice the value to draw: of the mean of this frame and the last, or of the last four (still). */
static int MeanSum(int now, const int *before, int still)
{
    if (still)
        return (int)(((long long)now + before[0] + before[1] + before[2]) >> 2) * 2;
    return (int)(((long long)now + before[0]) >> 1) * 2;          /* stays in range: halves first */
}

/* The same for matrix entries, in half units. */
static int MeanHalf(int now, const int *before, int still)
{
    return still ? (now + before[0] + before[1] + before[2]) >> 1 : now + before[0];
}

/* "before" holds the last frames' values, newest first. */
static void Remember(int *before, int now)
{
    before[2] = before[1];
    before[1] = before[0];
    before[0] = now;
}

/* A rope: the held value moves only as far as needed to stay within "len" of the target (no jump on release). */
static long long Rope(long long held, long long target, long long len)
{
    return target - held > len ? target - len : held - target > len ? target + len : held;
}

#define CAM_BOX       0x88u             /* 6 int32 following the position (+0x88..+0x9C), they alternate with it */
typedef struct { int view, pos[3], box[6]; short m[27]; } Pose;
typedef struct {
    Pose game, drawn;
    int have, held, sum_pos[9], sum_m[27];
    int was_pos[9][STILL_POSES - 1], was_m[27][STILL_POSES - 1];    /* the game's last poses, newest first */
} SteadyCam;
static SteadyCam g_cam[2];

static short *CamMatrix(unsigned char *cam, int i)   /* entry i of the three matrices */
{
    return (short *)(cam + 0x28 + i / 9 * 0x20) + i % 9;
}

/* The second and third matrices from the first, as FUN_0046BDD0 makes them: its transpose, and that with the y row
 * times 0x1111 / 0x1000 (truncated towards zero). */
static void CamDerive(short *m)
{
    int i;
    for (i = 0; i < 9; i++) {
        m[9 + i] = m[i % 3 * 3 + i / 3];
        m[18 + i] = (short)(m[9 + i] * (i / 3 == 1 ? 0x1111 : 0x1000) / 0x1000);
    }
}

/* TEMP diagnostic (INI CamLog2 = 1): one line per drawn frame of the first camera, what the game's camera moved
 * since its last frame and what the drawn one moved since the last drawn, to tell camera judder from anything else. */
#define CAMLOG_LINES  36000         /* ten minutes at 60 */
static int g_camlog;

static void CamLog(const Pose *game, const Pose *was, const Pose *drawn, const Pose *drew, int cut)
{
    static unsigned int lines;
    char text[512];
    int i, at;
    if (lines >= CAMLOG_LINES)
        return;
    at = snprintf(text, sizeof text, "TEMP cam %u t %lu cut %d game pos", ++lines, (unsigned long)GetTickCount(), cut);
    for (i = 0; i < 3; i++)
        at += snprintf(text + at, sizeof text - at, " %d", game->pos[i] - was->pos[i]);
    at += snprintf(text + at, sizeof text - at, " m");
    for (i = 0; i < 9; i++)
        at += snprintf(text + at, sizeof text - at, " %d", game->m[i] - was->m[i]);
    at += snprintf(text + at, sizeof text - at, " | drawn pos");
    for (i = 0; i < 3; i++)
        at += snprintf(text + at, sizeof text - at, " %d", drawn->pos[i] - drew->pos[i]);
    at += snprintf(text + at, sizeof text - at, " m");
    for (i = 0; i < 9; i++)
        at += snprintf(text + at, sizeof text - at, " %d", drawn->m[i] - drew->m[i]);
    TLog("%s", text);
}

static void CamHold(SteadyCam *s, unsigned char *cam)
{
    Pose now;
    Pose drew = s->drawn;                /* TEMP, for CamLog */
    const Pose *last = &s->game;
    short made[27];
    int i, k, cut, still;
    now.view = *(int *)(cam + CAM_VIEW);
    memcpy(now.pos, cam + CAM_POS, sizeof now.pos);
    memcpy(now.box, cam + CAM_BOX, sizeof now.box);
    for (i = 0; i < 27; i++)
        now.m[i] = *CamMatrix(cam, i);
    cut = !s->have || now.view != last->view;
    for (i = 0; !cut && i < 3; i++)
        cut = llabs((long long)now.pos[i] - last->pos[i]) > CUT_MOVE;
    for (i = 0; !cut && i < 27; i++)
        cut = abs(now.m[i] - last->m[i]) > CUT_TURN;
    /* The mean of the last poses cancels the frame-to-frame alternation; kept as sums (half units), the drawn
     * pose then moves only once the mean is a little away, so the slow sway at rest does not step it either. */
    still = 1;
    for (i = 0; i < 9; i++) {
        int a = i < 3 ? now.pos[i] : now.box[i - 3];
        if (cut)
            for (k = 0; k < STILL_POSES - 1; k++)
                s->was_pos[i][k] = a;
        still &= Still(a, s->was_pos[i], STILL_MOVE);
    }
    for (i = 0; i < 27; i++) {
        if (cut)
            for (k = 0; k < STILL_POSES - 1; k++)
                s->was_m[i][k] = now.m[i];
        if (i < 9)                               /* the other two matrices are made from the first */
            still &= Still(now.m[i], s->was_m[i], STILL_TURN);
    }
    for (i = 0; i < 9; i++) {
        int a = i < 3 ? now.pos[i] : now.box[i - 3];
        int sum = MeanSum(a, s->was_pos[i], still);
        s->sum_pos[i] = cut ? sum : (int)Rope(s->sum_pos[i], sum, HOLD_MOVE);
        Remember(s->was_pos[i], a);
        if (i < 3)
            *(int *)(cam + CAM_POS + i * 4) = s->drawn.pos[i] = s->sum_pos[i] / 2;
        else
            *(int *)(cam + CAM_BOX + (i - 3) * 4) = s->drawn.box[i - 3] = s->sum_pos[i] / 2;
    }
    for (i = 0; i < 27; i++) {
        int sum = MeanHalf(now.m[i], s->was_m[i], still);
        s->sum_m[i] = cut ? sum : (int)Rope(s->sum_m[i], sum, HOLD_TURN);
        s->drawn.m[i] = (short)(s->sum_m[i] >> 1);
        Remember(s->was_m[i], now.m[i]);
    }
    memcpy(made, now.m, sizeof made);
    CamDerive(made);
    if (!memcmp(made, now.m, sizeof made))       /* made as expected: the drawn ones are made the same way */
        CamDerive(s->drawn.m);
    for (i = 0; i < 27; i++)
        *CamMatrix(cam, i) = s->drawn.m[i];
    if (g_camlog && s == &g_cam[0] && s->have)
        CamLog(&now, &s->game, &s->drawn, &drew, cut);
    s->game = now;
    s->have = s->held = 1;
}

/* Put the game's values back, except where the game has written since. */
static void CamRelease(SteadyCam *s, unsigned char *cam)
{
    int i;
    if (!s->held)
        return;
    s->held = 0;
    for (i = 0; i < 3; i++) {
        int *pos = (int *)(cam + CAM_POS + i * 4);
        if (*pos == s->drawn.pos[i])
            *pos = s->game.pos[i];
    }
    for (i = 0; i < 6; i++) {
        int *box = (int *)(cam + CAM_BOX + i * 4);
        if (*box == s->drawn.box[i])
            *box = s->game.box[i];
    }
    for (i = 0; i < 27; i++)
        if (*CamMatrix(cam, i) == s->drawn.m[i])
            *CamMatrix(cam, i) = s->game.m[i];
}

/* Interpolation (see the top) */
#define CUR_BUFFER    0x008B1330u       /* 0 or 1: the buffers in use this frame */
#define CUR_CDB       0x00AE07D8u       /* -> its primitives and 2D lists */
#define CDB_FIRST     0x0095B868u
#define CDB_SIZE      0x000C27B8u
#define CDB_PRIMS     0x244u            /* first primitive; the next free one is at CDB_NEXT */
#define CDB_NEXT      0xC27A4u
#define CDB_2D_LIST   0x1E4u
#define CDB_2D_ENV    0x1E8u
#define CAM_OT        0x008B9CD4u       /* the first camera's +0x89A0: its draw environment and 3D ordering table */
#define OT_FIRST      0x008B140Cu
#define OT_SIZE       0x4464u
#define OT_LIST       0x5Cu
#define OT_DEPTH      0x00AE13FCu
#define ENV_CLEAR     0x18u             /* byte PutDrawEnv clears */
#define GAME_STATE    0x00AE3DA0u       /* 6, 7: in a race */
#define PAUSE_MENU    0x00AE1740u
#define PAUSED        0x00AE1741u
#define NETWORK       0x004B2490u
#define NO_DRAW       0x004A0094u       /* not 0: the window is away, nothing is drawn */
#define VIDEO_MODE    0x004A00C0u       /* 0x69: 3dfx */
#define BUDGET        0x004B5CB8u       /* primitives a list walk may still draw */
#define FLIP_PTR      0x00688C34u       /* r_3dfx2's Flip: show the back buffer, clear the next */

/* Frames shown per second (see Frame rate at the top): g_fps is the rate of the display's ticks over the g_rate logic
 * steps; above g_rate there is interpolation, below it some steps are not shown. */
static int g_fps = 60;
static int g_native = 60;           /* INI NativeFPS: 30, 35 or 60 */
static int g_wanted_fps = 120;      /* INI FrameRate: 60 (off) to 360 */
int g_replay;                       /* the builders are running for an intermediate frame */
static unsigned int g_step = 2;     /* race frames built, to know that two poses are consecutive */
static int g_planned;               /* the state before this step's scene building is saved */
static int g_steadycam;             /* INI SteadyCamera */
/* The last costs, in performance counts: of one intermediate frame and of the game's own work in a step */
#define RECENT        32
typedef struct { double v[RECENT]; int n, at; } Recent;
static Recent g_icost, g_mcost;
static double g_decay = 1.0;        /* lowers g_icost's estimate while none is drawn, so that one is tried again */
static LONGLONG g_left;             /* when the race frame's limiter call was last returned from */

static void RecentAdd(Recent *r, double v)
{
    double most = 2.0 * (double)g_freq.QuadPart / g_rate;    /* a hitch counts as two steps */
    r->v[r->at] = v < most ? v : most;
    r->at = (r->at + 1) % RECENT;
    if (r->n < RECENT)
        r->n++;
}

/* The 75th percentile, 0 while there is nothing. */
static double RecentHigh(const Recent *r)
{
    double sorted[RECENT];
    int i, j;
    if (!r->n)
        return 0.0;
    for (i = 0; i < r->n; i++) {
        double v = r->v[i];
        for (j = i; j > 0 && sorted[j - 1] > v; j--)
            sorted[j] = sorted[j - 1];
        sorted[j] = v;
    }
    return sorted[(r->n - 1) * 3 / 4];
}

static int InRace(void);

/* TEMP profiler: a frame was shown at "when" (the game's own flip: as the limiter's call returns). */
static void Presented(LONGLONG when)
{
    static LONGLONG last;
    if (!g_profile)
        return;
    if (last && g_fps > g_rate && InRace()) {
        double gap = (when - last) * 1000.0 / g_freq.QuadPart;
        if (gap > g_pv[V_GAP])
            g_pv[V_GAP] = gap;
        if (gap > 1500.0 / g_fps)
            PCount(C_LONG);
    }
    last = when;
}

/* The game's data: everything but the two primitive buffers (the step's frame stays in one, the intermediate frames
 * go into the other) and the sound structures, which the sound thread writes. */
static const struct { unsigned int from, to; } g_region[] = {
    {0x004A0000u, 0x008A7000u}, {0x008A9000u, CDB_FIRST}, {CDB_FIRST + 2 * CDB_SIZE, 0x00AE6000u}};
#define REGIONS       3
#define BLOCK         1024u
#define STATE_MAX     0x00646000u
static unsigned char *g_before;     /* the data as the scene building found it */
static unsigned char *g_after;      /* the blocks that have changed since, as they are now */
static unsigned char g_changed[STATE_MAX / BLOCK + REGIONS];
static int *g_seed;                 /* the C library's random seed, on the heap */
static int g_seed_before;

__attribute__((target("sse2"))) static int Same(const unsigned char *a, const unsigned char *b, unsigned int n)
{
    unsigned int i;
    for (i = 0; i + 64 <= n; i += 64) {
        __m128i x = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(a + i)), _mm_loadu_si128((const __m128i *)(b + i)));
        __m128i y = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(a + i + 16)),
                                  _mm_loadu_si128((const __m128i *)(b + i + 16)));
        __m128i z = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(a + i + 32)),
                                  _mm_loadu_si128((const __m128i *)(b + i + 32)));
        __m128i w = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(a + i + 48)),
                                  _mm_loadu_si128((const __m128i *)(b + i + 48)));
        x = _mm_or_si128(_mm_or_si128(x, y), _mm_or_si128(z, w));
        if (_mm_movemask_epi8(_mm_cmpeq_epi8(x, _mm_setzero_si128())) != 0xFFFF)
            return 0;
    }
    return i == n || !memcmp(a + i, b + i, n - i);
}

static int *RandSeed(void)
{
    return (int *)(((unsigned char *(__cdecl *)(void))0x00480350u)() + 0x14);
}

static void StateSave(void)
{
    unsigned char *to = g_before;
    unsigned long long began = PStart();
    int r, phase = Phase(PH_SAVE);
    for (r = 0; r < REGIONS; r++) {
        unsigned int n = g_region[r].to - g_region[r].from;
        memcpy(to, (const void *)(UINT_PTR)g_region[r].from, n);
        to += n;
    }
    g_seed = RandSeed();
    g_seed_before = *g_seed;
    PEnd(P_STATE, began);
    PEnd(P_SAVE, began);
    g_phase = phase;
}

/* enter: put the saved data back, keeping what differs; else: put the kept data back again. */
static void StateSwap(int enter)
{
    unsigned long long began = PStart();
    unsigned int at = 0, block = 0, off;
    static int seed_after;
    int r, phase = Phase(PH_SWAP);
    for (r = 0; r < REGIONS; r++) {
        unsigned char *mem = (unsigned char *)(UINT_PTR)g_region[r].from;
        unsigned int size = g_region[r].to - g_region[r].from;
        for (off = 0; off < size; off += BLOCK, block++) {
            unsigned int n = size - off < BLOCK ? size - off : BLOCK;
            const unsigned char *before = g_before + at + off;
            if (enter) {
                g_changed[block] = !Same(mem + off, before, n);
                if (g_changed[block]) {
                    memcpy(g_after + at + off, mem + off, n);
                    memcpy(mem + off, before, n);
                }
            } else {
                const unsigned char *want = g_changed[block] ? g_after + at + off : before;
                if (!Same(mem + off, want, n))
                    memcpy(mem + off, want, n);
            }
        }
        at += size;
    }
    if (enter) {
        seed_after = *g_seed;
        *g_seed = g_seed_before;
    } else
        *g_seed = seed_after;
    PEnd(P_STATE, began);
    g_phase = phase;
}

static unsigned int g_interp_states;  /* TEMP test (INI InterpStates, a bit per extra game state, e.g. 4 = state 2) */

static int InRace(void)
{
    unsigned int state = *(volatile unsigned int *)GAME_STATE;
    return (state == 6 || state == 7 || (g_interp_states >> state & 1)) && !*(volatile unsigned char *)PAUSE_MENU &&
           !*(volatile unsigned char *)PAUSED && !*(volatile int *)CAM_SPLIT && !*(volatile int *)NETWORK &&
           !*(volatile int *)NO_DRAW && *(volatile int *)VIDEO_MODE == 0x69;
}

/* The camera as drawn in the last two steps */
typedef struct { unsigned int step; Pose pose; } CamShot;
static CamShot g_shot[2];           /* 0: the step before, 1: this one */

static void CamRecord(unsigned char *cam)
{
    Pose *p = &g_shot[1].pose;
    int i;
    g_shot[0] = g_shot[1];
    p->view = *(int *)(cam + CAM_VIEW);
    memcpy(p->pos, cam + CAM_POS, sizeof p->pos);
    memcpy(p->box, cam + CAM_BOX, sizeof p->box);
    for (i = 0; i < 27; i++)
        p->m[i] = *CamMatrix(cam, i);
    g_shot[1].step = g_step;
}

/* 1 if the camera jumped or changed between the last two steps: nothing lies in between. */
static int CamCut(void)
{
    const Pose *a = &g_shot[0].pose, *b = &g_shot[1].pose;
    int i;
    if (g_shot[1].step != g_step || g_shot[0].step != g_step - 1 || a->view != b->view)
        return 1;
    for (i = 0; i < 3; i++)
        if (llabs((long long)b->pos[i] - a->pos[i]) > CUT_MOVE)
            return 1;
    for (i = 0; i < 9; i++)
        if (abs(b->m[i] - a->m[i]) > CUT_TURN)
            return 1;
    return 0;
}

static int Lerp(int a, int b, int k, int parts)
{
    return (int)(a + ((long long)b - a) * k / parts);
}

/* A rotation k/parts of the way from a to b: each row on the straight line, with the length in between, so that a
 * turning wheel does not shrink. A quarter turn or more: b. */
static void MatrixLerp(const short *a, const short *b, short *out, int k, int parts)
{
    double t = (double)k / parts, r[3][3];
    int i, j;
    for (i = 0; i < 3; i++) {
        double dot = 0.0, la = 0.0, lb = 0.0, lr = 0.0, scale;
        for (j = 0; j < 3; j++) {
            double x = a[i * 3 + j], y = b[i * 3 + j];
            r[i][j] = x + (y - x) * t;
            dot += x * y;
            la += x * x;
            lb += y * y;
            lr += r[i][j] * r[i][j];
        }
        if (dot <= 0.0 || lr <= 0.0) {
            memcpy(out, b, 9 * sizeof *out);
            return;
        }
        scale = (sqrt(la) + (sqrt(lb) - sqrt(la)) * t) / sqrt(lr);
        for (j = 0; j < 3; j++)
            r[i][j] *= scale;
    }
    for (i = 0; i < 9; i++)
        out[i] = (short)floor(r[i / 3][i % 3] + 0.5);  /* not lrint: the game may have changed the rounding */
}

static void CamInterpolate(unsigned char *cam, int k, int parts)
{
    const Pose *a = &g_shot[0].pose, *b = &g_shot[1].pose;
    short m[27], made[27];
    int i;
    for (i = 0; i < 3; i++)
        *(int *)(cam + CAM_POS + i * 4) = Lerp(a->pos[i], b->pos[i], k, parts);
    for (i = 0; i < 6; i++)
        *(int *)(cam + CAM_BOX + i * 4) = Lerp(a->box[i], b->box[i], k, parts);
    for (i = 0; i < 27; i += 9)
        MatrixLerp(a->m + i, b->m + i, m + i, k, parts);
    memcpy(made, b->m, sizeof made);
    CamDerive(made);
    if (!memcmp(made, b->m, sizeof made))
        CamDerive(m);
    for (i = 0; i < 27; i++)
        *CamMatrix(cam, i) = m[i];
}

/* Field of view: the culling of both cameras (half width, half height and radius of FUN_0040DD50's view) follows a
 * widened view, and goes back once after it. */
#define CAM_HALF_W    0xC4u
#define CAM_HALF_H    0xC8u
#define CAM_RADIUS    0xCCu

static void FovCulling(void)
{
    static int written;
    double k = FovOpen(), w = g_widen, hw, hh;
    int i;
    if (w <= 1.0 && !written)
        return;                      /* as PatchWide left it */
    written = w > 1.0;
    hw = (int)(160.0 * k * w + 0.5);
    hh = (int)(120.0 * w + 0.5);
    for (i = 0; i < 1 + (*(volatile int *)CAM_SPLIT != 0); i++) {
        unsigned int cam = i ? CAM_FIRST + CAM_NEXT : CAM_FIRST;
        *(volatile int *)(cam + CAM_HALF_W) = (int)hw;
        *(volatile int *)(cam + CAM_HALF_H) = (int)hh;
        *(volatile int *)(cam + CAM_RADIUS) = (int)(sqrt(hw * hw + 120.0 * w * 120.0 * w) + 0.5);
    }
}

/* FRUSTUM-BEGIN */
/* The four corners of a view of half angle tangents th, tv, at the depth the game reaches with a view of tangents k
 * and 0.75 (its corners' z: far * sqrt(1 + k^2 + 0.5625) / (1.25 * sqrt(1 + k^2))), as x, y, z in 1/16 units. */
static void FovCornersOf(int far_z, double k, double th, double tv, short corner[4][3])
{
    double z = far_z * sqrt(1.0 + k * k + 0.5625) / (1.25 * sqrt(1.0 + k * k)) / 16.0;
    int i;
    for (i = 0; i < 4; i++) {
        corner[i][0] = (short)((i & 1 ? -th : th) * z);
        corner[i][1] = (short)((i & 2 ? tv : -tv) * z);
        corner[i][2] = (short)z;
    }
}
/* FRUSTUM-END */

#define FAR_Z         0x00AE13F0u       /* int: the view's far distance */
#define VIEW_CORNERS  0x00AE1228u       /* FUN_0040DD50: 4 corners, int16 x, y, z and padding, camera space */

/* Called inside FUN_0040DD50 with the corners still in camera space. */
static void __cdecl __attribute__((force_align_arg_pointer)) FovCorners(void)
{
    short corner[4][3];
    double k = FovOpen();
    int i;
    if (g_widen <= 1.0)
        return;
    FovCornersOf(*(volatile int *)FAR_Z, k, k * g_widen, 0.75 * g_widen, corner);
    for (i = 0; i < 4; i++)
        memcpy((void *)(UINT_PTR)(VIEW_CORNERS + i * 8), corner[i], sizeof corner[i]);
}

/* The corners' units go from 1/4 to 1/16 (one shift down where they are made, six up where their bounds are used),
 * and FovCorners is called before the camera turns them. All or nothing. */
static int PatchFrustum(void)
{
    static const struct { unsigned int at; unsigned char len, code[7]; } shift[7] = {
        {0x40DE79, 3, {0xC1, 0xF8, 2}},                   {0x40ECD3, 7, {0xC1, 0xA5, 0x78, 0xFF, 0xFF, 0xFF, 2}},
        {0x40ECDA, 4, {0xC1, 0x65, 0x8C, 2}},             {0x40ECDE, 4, {0xC1, 0x65, 0x88, 2}},
        {0x40ECE2, 4, {0xC1, 0x65, 0x84, 2}},             {0x40ECE6, 7, {0xC1, 0xA5, 0x7C, 0xFF, 0xFF, 0xFF, 2}},
        {0x40ECED, 4, {0xC1, 0x65, 0x90, 2}}};
    static const unsigned char at_turn[7] = {0x8B, 0x45, 0x08, 0x66, 0x8B, 0x40, 0x28};
    unsigned char *stub, *p, code[7] = {0xE8, 0, 0, 0, 0, 0x90, 0x90};
    DWORD old;
    int i, rel;
    for (i = 0; i < 7; i++)
        if (memcmp((const void *)(UINT_PTR)shift[i].at, shift[i].code, shift[i].len))
            return 0;
    if (memcmp((const void *)0x40E6DD, at_turn, sizeof at_turn))
        return 0;
    stub = p = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stub || !VirtualProtect((void *)0x40DE79, 0x40ECF1 - 0x40DE79, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    *p++ = 0x60;                                               /* pushad */
    *p++ = 0xE8;                                               /* call FovCorners */
    rel = (int)((UINT_PTR)FovCorners - (UINT_PTR)(p + 4));
    memcpy(p, &rel, 4); p += 4;
    *p++ = 0x61;                                               /* popad */
    memcpy(p, at_turn, sizeof at_turn); p += sizeof at_turn;   /* the replaced instructions */
    *p = 0xC3;
    rel = (int)((UINT_PTR)stub - (0x40E6DD + 5));
    memcpy(code + 1, &rel, 4);
    memcpy((void *)0x40E6DD, code, sizeof code);
    for (i = 0; i < 7; i++)
        *(unsigned char *)(UINT_PTR)(shift[i].at + shift[i].len - 1) = 4;
    VirtualProtect((void *)0x40DE79, 0x40ECF1 - 0x40DE79, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)0x40DE79, 0x40ECF1 - 0x40DE79);
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    return 1;
}

/* In place of the first camera's sky call: from here on the scene is built. */
void __cdecl __attribute__((force_align_arg_pointer)) SteadySky(unsigned char *cam)
{
    unsigned long long began;
    PLap(P_GHEAD, &g_mark);
    FovCulling();
    FovProjection(1);
    /* the state for this step's intermediate frames, if they are likely to be wanted */
    /* (a wide margin: FrameWait decides, once it knows how late the step is; always when the last step's own frame
     * was left out, as an intermediate is then all there is to show) */
    g_planned = g_fps > g_rate && InRace() &&
                (g_hide_draw || RecentHigh(&g_mcost) + RecentHigh(&g_icost) * g_decay < 1.25 * g_freq.QuadPart / g_rate);
    if (g_planned)
        StateSave();
    began = PStart();
    if (g_steadycam) {
        CamHold(&g_cam[0], (unsigned char *)CAM_FIRST);
        if (*(volatile int *)CAM_SPLIT)
            CamHold(&g_cam[1], (unsigned char *)(CAM_FIRST + CAM_NEXT));
        else
            g_cam[1].have = 0;
    }
    if (g_fps > g_rate)
        CamRecord((unsigned char *)CAM_FIRST);
    PEnd(P_CAM, began);
    g_phase = PH_SCENE;
    ((void (__cdecl *)(void *))SKY_DRAW)(cam);
}

/* In place of the call after the last scene builder. */
void __cdecl __attribute__((force_align_arg_pointer)) SteadyDrawn(void)
{
    unsigned long long began = PStart();
    PLap(P_GBUILD, &g_mark);
    g_phase = PH_TAIL;
    CamRelease(&g_cam[0], (unsigned char *)CAM_FIRST);
    CamRelease(&g_cam[1], (unsigned char *)(CAM_FIRST + CAM_NEXT));
    FovProjection(0);
    PEnd(P_CAM, began);
    ((void (__cdecl *)(void))DRAWN_NEXT)();
}

/* Steady cars. FUN_0043F21B(camera, car) draws a car: body, shadow (FUN_00440ED1), wheels, wheel dust, antenna. It is
 * called only from the world drawing (FUN_0040DD50), in the steady camera's window, once per car and per camera. The
 * pose it reads: the body's position (+0x1B0, 3 int32) and matrix (+0x1C8, 9 int16); of each wheel (every 0x110
 * bytes) its position (+0x2F8), matrix (+0x310, steering and spin included) and ground height under it (+0x2B4, for
 * the shadow); of each antenna part (list at +0x6A4) its two bend angles (+0x3C, +0x44). All positions 4096 = one
 * world unit.
 *
 * The wheels' matrices are made by the car's physics (FUN_004460C5): it turns the spin angle (+0x294, every 0x110)
 * by the speed over the wheel's radius and writes the matrix from it, the car's own and the steering. The drawing
 * only reads the matrix, so holding the matrix is what holds the wheel. */
#define CAR_DRAW      0x0043F21Bu       /* cdecl (camera, car) */
#define CAR_POS       0x1B0u
#define CAR_MATRIX    0x1C8u
#define CAR_WHEELS    4
#define WHEEL_STRIDE  0x110u
#define WHEEL_GROUND  0x2B4u
#define WHEEL_POS     0x2F8u
#define WHEEL_MATRIX  0x310u
#define CAR_PARTS     0x6A4u            /* antenna: linked list, next part at +0 */
#define PART_ANGLE_X  0x3Cu
#define PART_ANGLE_Z  0x44u
#define PARTS_MAX     4                 /* parts beyond these are drawn as the game has them */
#define CAR_INTS      (3 + CAR_WHEELS * 4 + PARTS_MAX * 2)
#define CAR_SHORTS    (9 * (1 + CAR_WHEELS))     /* the body's matrix, then the wheels' */
#define CAR_PLACES    (3 + CAR_WHEELS * 4)       /* of the ints, positions and heights: the antenna's angles follow */
#define WHEEL_STILL   64                        /* a wheel's matrix within this is turning slowly */
#define CAR_HOLD_TURN (4 * 2)           /* in sums of two (half units), as HOLD_TURN and HOLD_MOVE */
#define CAR_HOLD_MOVE (512 * 2)         /* 1/8 world unit: the physics' rounding at rest */
#define CAR_SLOTS     32                /* 16 cars in the game's array, and the menu's */

typedef struct {
    unsigned char *car;
    int have, nint;
    int game[CAR_INTS], drawn[CAR_INTS], sum[CAR_INTS];
    short mgame[CAR_SHORTS], mdrawn[CAR_SHORTS];
    int msum[CAR_SHORTS];
    int was[CAR_INTS][STILL_POSES - 1], mwas[CAR_SHORTS][STILL_POSES - 1];  /* the last poses, newest first */
} SteadyCarPose;
static SteadyCarPose g_car[CAR_SLOTS];

/* Where the pose of "car" lives; returns the number of ints. */
static int CarFields(unsigned char *car, int **at, short **m)
{
    unsigned char *part;
    int i, j, n = 0;
    for (i = 0; i < 3; i++)
        at[n++] = (int *)(car + CAR_POS) + i;
    for (j = 0; j < CAR_WHEELS; j++) {
        for (i = 0; i < 3; i++)
            at[n++] = (int *)(car + WHEEL_POS + j * WHEEL_STRIDE) + i;
        at[n++] = (int *)(car + WHEEL_GROUND + j * WHEEL_STRIDE);
    }
    for (part = *(unsigned char **)(car + CAR_PARTS), j = 0; part && j < PARTS_MAX;
         part = *(unsigned char **)part, j++) {
        at[n++] = (int *)(part + PART_ANGLE_X);
        at[n++] = (int *)(part + PART_ANGLE_Z);
    }
    for (i = 0; i < CAR_SHORTS; i++)
        m[i] = (short *)(car + (i < 9 ? CAR_MATRIX : WHEEL_MATRIX + (i / 9 - 1) * WHEEL_STRIDE)) + i % 9;
    return n;
}

static SteadyCarPose *CarSlot(unsigned char *car)
{
    static unsigned int next;
    SteadyCarPose *s;
    int i;
    for (i = 0; i < CAR_SLOTS; i++)
        if (g_car[i].car == car)
            return &g_car[i];
    s = &g_car[next++ % CAR_SLOTS];
    s->car = car;
    s->have = 0;
    return s;
}

/* Move the history on by the pose read from the game: the drawn pose follows the mean of this one and the last. */
static void CarAdvance(SteadyCarPose *s, const int *now, int n, const short *m)
{
    int i, j, k, still = 1, cut = !s->have || n != s->nint;
    /* a car that jumped (restart, put back on the track) is not averaged with where it was */
    for (i = 0; !cut && i < 3; i++)
        cut = llabs((long long)now[i] - s->game[i]) > CUT_MOVE;
    for (i = 0; !cut && i < 9; i++)
        cut = abs(m[i] - s->mgame[i]) > CUT_TURN;
    for (i = 0; i < n; i++) {
        if (cut)
            for (k = 0; k < STILL_POSES - 1; k++)
                s->was[i][k] = now[i];
        if (i < CAR_PLACES)
            still &= Still(now[i], s->was[i], STILL_MOVE);
    }
    for (i = 0; i < CAR_SHORTS; i++) {
        if (cut)
            for (k = 0; k < STILL_POSES - 1; k++)
                s->mwas[i][k] = m[i];
        still &= Still(m[i], s->mwas[i], i < 9 ? STILL_TURN : WHEEL_STILL);
    }
    for (i = 0; i < n; i++) {
        int sum = MeanSum(now[i], s->was[i], still && i < CAR_PLACES);
        s->sum[i] = cut ? sum : (int)Rope(s->sum[i], sum, CAR_HOLD_MOVE);
        s->drawn[i] = s->sum[i] / 2;
        s->game[i] = now[i];
        Remember(s->was[i], now[i]);
    }
    for (j = 0; j < CAR_SHORTS; j += 9) {
        int spun = cut;                  /* a wheel turning fast: the mean of two such matrices would shrink it */
        for (i = j; !spun && i < j + 9; i++)
            spun = abs(m[i] - s->mgame[i]) > CUT_TURN;
        {   /* the whole matrix on one rope: entries moved on their own would shear it (a wheel seemed to bend) */
            int sum[9], dist = 0, len = CAR_HOLD_TURN;
            for (i = 0; i < 9; i++) {
                sum[i] = spun ? 2 * m[j + i] : MeanHalf(m[j + i], s->mwas[j + i], still);
                if (abs(sum[i] - s->msum[j + i]) > dist) dist = abs(sum[i] - s->msum[j + i]);
            }
            for (i = 0; i < 9; i++) {
                if (spun)
                    s->msum[j + i] = sum[i];
                else if (dist > len)               /* move every entry by the same share of its way */
                    s->msum[j + i] += (int)((long long)(sum[i] - s->msum[j + i]) * (dist - len) / dist);
                s->mdrawn[j + i] = (short)(s->msum[j + i] >> 1);
                s->mgame[j + i] = m[j + i];
                Remember(s->mwas[j + i], m[j + i]);
            }
        }
    }
    s->nint = n;
    s->have = 1;
}

static int g_steadycars;            /* INI SteadyCars; the draw hooks also serve ExactCars alone */

/* Interpolation: each car's pose as drawn in the last two steps */
typedef struct {
    unsigned char *car;
    unsigned int step[2];           /* 0: the step before, 1: the latest */
    int nint[2], v[2][CAR_INTS];
    short m[2][CAR_SHORTS];
} CarShot;
static CarShot g_carshot[CAR_SLOTS];

static CarShot *CarShotOf(unsigned char *car)
{
    static unsigned int next;
    CarShot *s;
    int i;
    for (i = 0; i < CAR_SLOTS; i++)
        if (g_carshot[i].car == car)
            return &g_carshot[i];
    s = &g_carshot[next++ % CAR_SLOTS];
    memset(s, 0, sizeof *s);
    s->car = car;
    return s;
}

/* The values in the car now are the ones it is drawn with. */
static void CarRecord(unsigned char *car, int *const *at, short *const *m, int n)
{
    CarShot *s = CarShotOf(car);
    int i;
    if (s->step[1] != g_step) {
        s->step[0] = s->step[1];
        s->nint[0] = s->nint[1];
        memcpy(s->v[0], s->v[1], sizeof s->v[0]);
        memcpy(s->m[0], s->m[1], sizeof s->m[0]);
    }
    s->step[1] = g_step;
    s->nint[1] = n;
    for (i = 0; i < n; i++)
        s->v[1][i] = *at[i];
    for (i = 0; i < CAR_SHORTS; i++)
        s->m[1][i] = *m[i];
}

/* A car in an intermediate frame: k/parts of the way between its two drawn poses; one that was not drawn before, or
 * that jumped, as in the step's own frame. The data is put back afterwards with all the rest (StateSwap). */
static void CarReplay(unsigned char *cam, unsigned char *car, int k, int parts)
{
    CarShot *s = CarShotOf(car);
    int *at[CAR_INTS], n, i, j, between;
    short *m[CAR_SHORTS], out[9];
    n = CarFields(car, at, m);
    if (s->step[1] == g_step && n == s->nint[1]) {
        between = s->step[0] == g_step - 1 && s->nint[0] == n;
        for (i = 0; between && i < 3; i++)
            between = llabs((long long)s->v[1][i] - s->v[0][i]) <= CUT_MOVE;
        for (i = 0; i < n; i++) {
            int a = between ? s->v[0][i] : s->v[1][i], b = s->v[1][i];
            /* an antenna angle that wrapped round is not passed through the middle */
            *at[i] = i >= CAR_PLACES && abs(b - a) > 2048 ? b : Lerp(a, b, k, parts);
        }
        for (j = 0; j < CAR_SHORTS; j += 9) {
            MatrixLerp((between ? s->m[0] : s->m[1]) + j, s->m[1] + j, out, k, parts);
            for (i = 0; i < 9; i++)
                *m[j + i] = out[i];
        }
    }
    g_cardraw = 1;
    ((void (__cdecl *)(void *, void *))CAR_DRAW)(cam, car);
    g_cardraw = 0;
}

static int g_replay_k, g_replay_parts;

/* In place of the calls that draw a car. */
void __cdecl __attribute__((force_align_arg_pointer)) SteadyCar(unsigned char *cam, unsigned char *car)
{
    SteadyCarPose *s = CarSlot(car);
    int *at[CAR_INTS], now[CAR_INTS], n, i;
    short *m[CAR_SHORTS], mnow[CAR_SHORTS];
    unsigned long long began;
    if (g_replay) {
        CarReplay(cam, car, g_replay_k, g_replay_parts);
        return;
    }
    if (!g_steadycars) {                 /* only marks the car's polygons */
        if (g_fps > g_rate) {
            n = CarFields(car, at, m);
            CarRecord(car, at, m, n);
        }
        g_cardraw = 1;
        ((void (__cdecl *)(void *, void *))CAR_DRAW)(cam, car);
        g_cardraw = 0;
        return;
    }
    began = PStart();
    n = CarFields(car, at, m);
    for (i = 0; i < n; i++)
        now[i] = *at[i];
    for (i = 0; i < CAR_SHORTS; i++)
        mnow[i] = *m[i];
    /* split screen: the second camera draws the same frame's pose, the history moves once per frame */
    if (!s->have || n != s->nint || !*(volatile int *)CAM_SPLIT || cam != (unsigned char *)(CAM_FIRST + CAM_NEXT))
        CarAdvance(s, now, n, mnow);
    for (i = 0; i < n; i++)
        *at[i] = s->drawn[i];
    for (i = 0; i < CAR_SHORTS; i++)
        *m[i] = s->mdrawn[i];
    if (g_diag)
        CarWheelShape(mnow, s->mdrawn, CAR_SHORTS);    /* TEMP diagnostic */
    if (g_fps > g_rate)
        CarRecord(car, at, m, n);
    PEnd(P_CARS, began);
    g_cardraw = 1;
    ((void (__cdecl *)(void *, void *))CAR_DRAW)(cam, car);
    g_cardraw = 0;
    began = PStart();
    for (i = 0; i < n; i++)              /* the game's values back, except where the drawing has written since */
        if (*at[i] == s->drawn[i])
            *at[i] = now[i];
    for (i = 0; i < CAR_SHORTS; i++)
        if (*m[i] == s->mdrawn[i])
            *m[i] = mnow[i];
    PEnd(P_CARS, began);
}

/* Interpolation: the frames (see the top) */
#define WORLD_DRAW    0x0040DD50u       /* cdecl (camera) */
#define EFFECTS_DRAW  0x0046B443u       /* cdecl (camera) */
#define CLEAR_OT      0x00492970u       /* cdecl (list, entries) */
#define PUT_DRAW_ENV  0x00492D10u       /* cdecl (environment) */
#define PRESENT_BATCH 0x00406DEDu       /* cdecl (): the renderer draws what the walks queued */
#define FRAME_WAIT    0x00492C10u       /* cdecl (steps): the limiter */
#define PUT_DISP_ENV  0x00492D50u       /* cdecl (environment): returns it */
#define SHOW_CALL     0x0040B6C0u       /* the race frame's PutDispEnv and the walk of its 2D list */
#define WALK_2D_CALL  0x0040B769u

static int g_narrow2d;              /* the 2D lists are drawn through DrawOTag2D */

static void SwitchBank(int bank)
{
    static unsigned int frame[BANKS] = {0, 2}, seq[BANKS];
    static int now;
    frame[now] = g_frame;
    seq[now] = g_seq;
    now = bank;
    g_frame = frame[bank];
    g_seq = seq[bank];
    g_depth = g_depth_bank[bank];
    g_view = g_view_bank[bank];
    g_vtag = g_vtag_bank[bank];
    g_rec = g_rec_bank[bank];
    g_added = g_added_bank[bank];
    g_cell = g_cell_bank[bank];
}

/* One frame k/parts of the way from the last step's frame to the one just built, into the back buffer. */
static void RenderBetween(int k, int parts)
{
    unsigned int buffer = *(volatile unsigned int *)CUR_BUFFER, other = buffer ^ 1;
    unsigned char *cdb = (unsigned char *)(UINT_PTR)(CDB_FIRST + buffer * CDB_SIZE);
    unsigned char *env = (unsigned char *)(UINT_PTR)(OT_FIRST + buffer * OT_SIZE);
    unsigned char *spare = (unsigned char *)(UINT_PTR)(CDB_FIRST + other * CDB_SIZE);
    unsigned char *ot = (unsigned char *)(UINT_PTR)(OT_FIRST + other * OT_SIZE);
    unsigned char *cam = (unsigned char *)CAM_FIRST;
    void (__cdecl *const put_env)(void *) = (void (__cdecl *)(void *))PUT_DRAW_ENV;
    unsigned char clear3d = env[ENV_CLEAR], clear2d = cdb[CDB_2D_ENV + ENV_CLEAR];
    unsigned int depth;
    unsigned long long began = PStart(), lap = began, proj = g_pt[P_PROJ], preclip = g_pt[P_PRECLIP];

    g_in_between = 1;
    g_phase = PH_SCENE;
    StateSwap(1);
    PLap(P_ISWAPIN, &lap);
    SwitchBank(1);
    g_frame++;
    g_replay = 1;
    g_replay_k = k;
    g_replay_parts = parts;
    depth = *(volatile unsigned int *)OT_DEPTH;
    *(volatile unsigned int *)CUR_BUFFER = other;
    *(volatile unsigned int *)CUR_CDB = (unsigned int)(UINT_PTR)spare;
    *(volatile unsigned int *)CAM_OT = (unsigned int)(UINT_PTR)ot;
    *(unsigned int *)(spare + CDB_NEXT) = (unsigned int)(UINT_PTR)(spare + CDB_PRIMS);
    ((void (__cdecl *)(void *, unsigned int))CLEAR_OT)(ot + OT_LIST, depth + 2);
    CamInterpolate(cam, k, parts);
    FovProjection(1);
    ((void (__cdecl *)(void *))SKY_DRAW)(cam);
    PLap(P_ISKY, &lap);
    ((void (__cdecl *)(void *))WORLD_DRAW)(cam);
    PLap(P_IWORLD, &lap);
    ((void (__cdecl *)(void *))EFFECTS_DRAW)(cam);
    PLap(P_IFX, &lap);
    put_env(env);
    *(volatile int *)BUDGET = 6000;
    DrawOTag3D(ot + OT_LIST + depth * 4 + 4);
    FovProjection(0);
    PLap(P_IDRAW, &lap);
    g_replay = 0;
    SwitchBank(0);
    StateSwap(0);
    PLap(P_ISWAPOUT, &lap);

    /* the step's own 2D list, exactly as its own frame will draw it */
    put_env(cdb + CDB_2D_ENV);
    *(volatile int *)BUDGET = 6000;
    g_phase = PH_2D;
    if (g_narrow2d)
        DrawOTag2D(cdb + CDB_2D_LIST);
    else
        ((void (__cdecl *)(void *))DRAW_OTAG)(cdb + CDB_2D_LIST);
    PLap(P_I2D, &lap);
    g_phase = PH_PRESENT;
    ((void (__cdecl *)(void))PRESENT_BATCH)();
    PLap(P_IPRES, &lap);
    env[ENV_CLEAR] = clear3d;
    cdb[CDB_2D_ENV + ENV_CLEAR] = clear2d;
    if (g_profile) {
        g_pt[P_IPROJ] += g_pt[P_PROJ] - proj;
        g_pt[P_IPRECLIP] += g_pt[P_PRECLIP] - preclip;
    }
    PEnd(P_IRENDER, began);
    g_in_between = 0;
    g_phase = PH_DECIDE;
}

/* The buffers where RenderBetween takes them to be, and nothing waiting in the renderer. */
static int BuffersAsExpected(void)
{
    unsigned int buffer = *(volatile unsigned int *)CUR_BUFFER;
    const unsigned char *b = (const unsigned char *)GetModuleHandleA("r_3dfx2.dll");
    return b && buffer <= 1 && *(volatile unsigned int *)CUR_CDB == CDB_FIRST + buffer * CDB_SIZE &&
           *(volatile unsigned int *)CAM_OT == OT_FIRST + buffer * OT_SIZE &&
           *(volatile unsigned int *)OT_DEPTH <= (OT_SIZE - OT_LIST) / 4 - 2 &&
           *(const unsigned int *)(b + R3_BATCH_N) == 0 && *(void *volatile *)FLIP_PTR;
}

/* TICKS-BEGIN */
/* The display's ticks within one logic step, in units of 1 / (fps * rate) s: a step is "fps" units long and the ticks
 * are "rate" units apart, *first the place of this step's first one (exact, so nothing drifts). Writes their places,
 * returns how many there are; *first becomes the next step's. */
static int Ticks(int *first, int fps, int rate, int *place, int max)
{
    int n = 0, at;
    for (at = *first; at < fps && n < max; at += rate)
        place[n++] = at;
    *first = at - fps;
    return n;
}
/* TICKS-END */

static void __cdecl NoFlip(void) {}

/* In place of the race frame's PutDispEnv, which shows the back buffer through the renderer's Flip: nothing is shown
 * (nor cleared) when the back buffer holds no frame. */
static void *__cdecl __attribute__((force_align_arg_pointer)) ShowFrame(void *env)
{
    void (__cdecl **flip)(void) = (void (__cdecl **)(void))FLIP_PTR;
    void (__cdecl *kept)(void) = *flip;
    void *result;
    int hide = g_hide_flip && kept;
    g_hide_flip = 0;
    if (hide)
        *flip = NoFlip;
    result = ((void *(__cdecl *)(void *))PUT_DISP_ENV)(env);
    if (hide)
        *flip = kept;
    return result;
}

/* In place of the race frame's walk of its 2D list. */
static void __cdecl __attribute__((force_align_arg_pointer)) ShownOTag2D(void *ot)
{
    if (g_hide_draw)
        return;
    if (g_narrow2d)
        DrawOTag2D(ot);
    else
        ((void (__cdecl *)(void *))DRAW_OTAG)(ot);
}

#define TICKS_MAX     16                /* 360 ticks a second over 30 steps: 12 */

/* In place of the race frame's call to the limiter. The step's scene and HUD are built; the back buffer holds the last
 * step's frame, unless it was left out. After the return the game shows the back buffer and draws the step's frame
 * (see Frame rate and Pacing at the top).
 */
void __cdecl __attribute__((force_align_arg_pointer)) FrameWait(unsigned int arg)
{
    static int logged = -1, lines;
    static int first, fps_was, rate_was;     /* the next step's first tick, and the rates it was counted at */
    static LONGLONG last_due;                /* when the last frame was shown, or is to be */
    LARGE_INTEGER entered, now, after;
    LONGLONG step = g_freq.QuadPart / g_rate;
    double work, icost = 0.0, mcost = 0.0;
    int count = 0, k, state, race;
    int place[TICKS_MAX], tween[TICKS_MAX], ticks = 0, m = 0;
    int have = !g_hide_draw, draw = 1, fps = g_fps, between, screen, can;

    PLap(P_GTAIL, &g_mark);
    if (g_sampling)
        SpikeStart();
    g_phase = PH_LIMIT;
    QueryPerformanceCounter(&entered);
    work = g_left ? (double)(entered.QuadPart - g_left) : 0.0;
    if (work > 4.0 * step)               /* back from the menus or a load: no poses carry over */
        g_step += 2;
    else if (work - g_paced > 0.0)
        RecentAdd(&g_mcost, work - g_paced);
    ((void (__cdecl *)(unsigned int))FRAME_WAIT)(arg);
    g_phase = PH_DECIDE;

    race = InRace();
    state = *(volatile int *)GAME_STATE * 2 + race;
    if (state != logged && lines < 60) {
        lines++;
        logged = state;
        Log("Interpolation: game state %d, %s", state / 2, state & 1 ? "interpolating" : "frames at the step rate");
    }
    QueryPerformanceCounter(&now);
    {   /* TEMP: why steps go without an intermediate (counts over 120 steps) */
        static int calls, why[7], dl;
        int cut = CamCut(), buf = BuffersAsExpected();
        why[0] += !g_planned; why[1] += g_steps != 1; why[2] += !race; why[3] += cut; why[4] += !buf;
        if (g_planned && g_steps == 1 && race && !cut && buf) {
            double lag = (double)(now.QuadPart - g_due);
            why[5] += lag + RecentHigh(&g_icost) * g_decay + RecentHigh(&g_mcost) > step * 1.125;
        }
        if (++calls == 120 && dl < 300) {
            dl++;
            Log("TEMP skip why of 120: notplanned %d steps %d notrace %d cut %d buffers %d budget %d",
                why[0], why[1], why[2], why[3], why[4], why[5]);
            calls = 0; memset(why, 0, sizeof why);
        }
    }

    /* which of the display's ticks fall in this step, and whether the next step's own frame is one of them */
    if (fps != fps_was || g_rate != rate_was) {
        first = 0;
        fps_was = fps;
        rate_was = g_rate;
    }
    between = fps > g_rate;
    screen = *(volatile int *)VIDEO_MODE == 0x69 && !*(volatile int *)NO_DRAW && *(void *volatile *)FLIP_PTR != NULL;
    can = screen && (!between || (race && !CamCut() && BuffersAsExpected()));
    if (!can)
        first = 0;                       /* the step's own frame, and count anew from it */
    else if (!between || g_planned) {
        ticks = Ticks(&first, fps, g_rate, place, TICKS_MAX);
        draw = between ? first == 0 : first < fps;
    } else
        first = 0;
    for (k = 0; between && k < ticks; k++)
        if (place[k] || !have)           /* the one at the step's start is the last step's own frame */
            tween[m++] = place[k];
    if (m && (g_steps == 1 || !have)) {
        double lag = (double)(now.QuadPart - g_due);
        icost = RecentHigh(&g_icost) * g_decay;
        mcost = RecentHigh(&g_mcost);
        /* as many as leave the next step at most an eighth of a step late; one if there is nothing else to show */
        for (count = m; count > !have && lag + count * icost + mcost > step * 1.125; count--)
            ;
        if (g_profile) {
            g_pv[V_LAG] = lag * 1000.0 / g_freq.QuadPart;
            g_pv[V_IEST] = icost * 1000.0 / g_freq.QuadPart;
            g_pv[V_MEST] = mcost * 1000.0 / g_freq.QuadPart;
        }
    }
    g_step_race = race;                  /* sampler: of the step that runs from the limiter to its next call */
    g_step_skipped = race && between && m && !count;
    g_hide_flip = !have && !count;       /* nothing in the back buffer: the picture stays */
    g_swap_due = between ? g_due : 0;    /* interpolating: the last step's frame is due now */
    if (count) {
        void (__cdecl *const flip)(void) = *(void (__cdecl **)(void))FLIP_PTR;
        unsigned long long began = PStart(), part;
        LONGLONG end = g_due + step, spacing = g_freq.QuadPart / fps, due, soonest, latest;
        QueryPerformanceCounter(&now);
        if (have) {
            part = PStart();
            g_phase = PH_FLIP;
            flip();                      /* the last step's frame, when it would have been shown */
            g_phase = PH_DECIDE;
            PEnd(P_IFLIP, part);
            QueryPerformanceCounter(&now);
            last_due = now.QuadPart;
            Presented(last_due);
        }
        if (g_decay < 0.9)
            g_icost.n = g_icost.at = 0;  /* a try after a long pause: the old costs do not count */
        g_decay = 1.0;
        for (k = 0; k < count; k++) {
            int at = tween[(2 * k + 1) * m / (2 * count)];     /* all of them, or evenly thinned out */
            QueryPerformanceCounter(&now);
            RenderBetween(at, fps);
            QueryPerformanceCounter(&after);
            RecentAdd(&g_icost, (double)(after.QuadPart - now.QuadPart));
            PCount(C_INTER);
            /* at its tick, never closer to the frame before than 3/4 of the ticks' spacing */
            due = g_due + step * at / fps;
            soonest = last_due + spacing * 3 / 4;
            if (due < soonest)
                due = soonest;
            if (!g_rt_paces) {           /* this thread waits: earlier if the game's work needs the time */
                latest = end - (LONGLONG)(mcost + (count - 1 - k) * icost);
                if (due > latest) due = latest;
                if (due < soonest) due = soonest;
            }
            if (after.QuadPart > due + g_freq.QuadPart / 2000)
                PCount(C_LATE);
            g_swap_due = due;            /* the render thread shows it then */
            if (!g_rt_paces) {
                part = PStart();
                WaitUntil(due);          /* a late one is shown at once */
                PEnd(P_WAIT, part);
            }
            if (k < count - 1) {
                part = PStart();
                g_phase = PH_FLIP;
                flip();                  /* the game shows the last one */
                g_phase = PH_DECIDE;
                PEnd(P_IFLIP, part);
            }
            QueryPerformanceCounter(&now);
            last_due = now.QuadPart > due ? now.QuadPart : due;
            Presented(last_due);
            if (g_profile && k == 0)
                g_pv[V_SLOT] = (last_due - g_due) * 1000.0 / g_freq.QuadPart;
        }
        PEnd(P_INTER, began);
    } else {
        if (g_step_skipped) {
            g_decay *= 0.99;             /* a slow spell passes: try again */
            PCount(C_SKIP);
        }
        if (have) {
            last_due = now.QuadPart;     /* the game's flip, right after the return */
            Presented(last_due);
        }
    }
    g_hide_draw = !draw;
    g_step++;
    g_planned = 0;
    QueryPerformanceCounter(&now);
    g_left = now.QuadPart;
    g_paced = 0;
    g_mark = PStart();
    g_phase = PH_FLIP;                   /* the game's flip follows, then it draws the step's frame */
}

/* The sounds the world drawing starts and stops (from the cars' positions): not again in intermediate frames. */
#define QUIET(name, target) \
    void name(void); \
    __asm__(".text\n\t.globl _" #name "\n_" #name ":\n\tcmpl $0, _g_replay\n\tjne 1f\n" \
            "\tpushl $" #target "\n\tret\n1:\n\txorl %eax, %eax\n\tret\n");
QUIET(Sound1, 0x45CECD)
QUIET(Sound2, 0x45CF25)
QUIET(Sound3, 0x45D2FA)
QUIET(Sound4, 0x45D505)

/* The patches are collected while the code is checked, and written only if everything was found. */
typedef struct { unsigned int at; unsigned char len, bytes[20]; } Patch;
#define MAX_PATCHES   2700
static Patch g_patch[MAX_PATCHES];
static unsigned int g_npatch;
static const char *g_bad;           /* the first code that did not match */

static void Queue(unsigned int at, const void *bytes, int len)
{
    if (g_npatch == MAX_PATCHES) { g_bad = "patch table full"; return; }
    g_patch[g_npatch].at = at;
    g_patch[g_npatch].len = (unsigned char)len;
    memcpy(g_patch[g_npatch].bytes, bytes, len);
    g_npatch++;
}

static void Queue32(unsigned int at, unsigned int value) { Queue(at, &value, 4); }

/* A call to "to" at "at", padded with nops to len bytes. */
static void QueueCall(unsigned int at, const void *to, int len)
{
    unsigned char code[20];
    int rel = (int)((UINT_PTR)to - (at + 5));
    memset(code, 0x90, sizeof code);
    code[0] = 0xE8;
    memcpy(code + 1, &rel, 4);
    Queue(at, code, len);
}

/* Find the code matching pat (byte "wild" may be anything, -1 for none); there must be exactly "want" places. */
static unsigned int Find(const char *what, const unsigned char *pat, int len, int wild, unsigned int want,
                         unsigned int *at)
{
    const unsigned char *a = (const unsigned char *)CODE_FIRST, *end = (const unsigned char *)CODE_END;
    unsigned int n = 0;
    int i;
    for (; a + len <= end; a++) {
        if (*a != pat[0]) continue;
        for (i = 1; i < len && (i == wild || a[i] == pat[i]); i++)
            ;
        if (i < len) continue;
        if (n < want) at[n] = (unsigned int)(UINT_PTR)a;
        n++;
    }
    if (n != want) {
        if (!g_bad) g_bad = what;
        return 0;
    }
    return n;
}

static void Put32(unsigned char *p, unsigned int v) { memcpy(p, &v, 4); }

/* opcode (2 bytes), 32-bit address, and for len 10 a 32-bit immediate */
static void Absolute(unsigned char *p, unsigned char op0, unsigned char op1, unsigned int address, int value)
{
    p[0] = op0;
    p[1] = op1;
    Put32(p + 2, address);
    Put32(p + 6, (unsigned int)value);
}

/* Y: "mov eax,[VY]; imul eax,[H]" (160) and "mov eax,[H]; imul eax,[VY]" (4) read g_hy instead of H.
 * X: the 164 sites "mov eax,[H]; imul eax,[VX]", already on g_hx when the wide screen patch is in. */
static void QueueProjection(int wide)
{
    unsigned char pat[12] = {0xA1, 0, 0, 0, 0, 0x0F, 0xAF, 0x05};
    unsigned int at[PROJ_SITES], i, n;

    Put32(pat + 1, wide ? (unsigned int)(UINT_PTR)&g_hx : PROJ_H);
    Put32(pat + 8, VIEW_X);
    n = Find("x projection", pat, 12, -1, PROJ_SITES, at);
    for (i = 0; i < n; i++)
        Queue32(at[i] + 1, (unsigned int)(UINT_PTR)&g_hx);

    Put32(pat + 1, VIEW_Y);
    Put32(pat + 8, PROJ_H);
    n = Find("y projection", pat, 12, -1, 160, at);
    for (i = 0; i < n; i++)
        Queue32(at[i] + 8, (unsigned int)(UINT_PTR)&g_hy);

    Put32(pat + 1, PROJ_H);
    Put32(pat + 8, VIEW_Y);
    n = Find("y projection (reversed)", pat, 12, -1, 4, at);
    for (i = 0; i < n; i++)
        Queue32(at[i] + 1, (unsigned int)(UINT_PTR)&g_hy);
}

/* Near branch (Z <= H): the game stores the view x, y unprojected, as if the point were at z = H, even behind the
 * camera. With Hor+ such points are visible far more often (walls and ground alongside the car), and as the car
 * moves they stay put while their neighbours move: the polygons bend. For drawing only, they are now projected at
 * z' = max(z, NearPlane): x * g_hx / z', y * g_hy / z' (equal to the old values at z = H, so no seam there). The
 * game's own test and its stored z stay as they were (draw order, subdivision and the rest of its logic). */
static void QueueNear(unsigned char **mem)
{
    unsigned char pat[20] = {0xA1, 0, 0, 0, 0, 0xA3, 0, 0, 0, 0, 0xA1, 0, 0, 0, 0, 0xA3};
    unsigned char *s = *mem, *p = s;
    unsigned int at[PROJ_SITES], i, n;
    static const unsigned int view[2] = {VIEW_X, VIEW_Y}, scr[2] = {SCR_SX, SCR_SY};

    Put32(pat + 1, VIEW_X);
    Put32(pat + 6, SCR_SX);
    Put32(pat + 11, VIEW_Y);
    Put32(pat + 16, SCR_SY);
    *p++ = 0x52;                                               /* push edx */
    *p++ = 0xA1; Put32(p, VIEW_Z); p += 4;                     /* mov eax,[VZ] */
    *p++ = 0x3B; *p++ = 0x05; Put32(p, (unsigned int)(UINT_PTR)&g_znear); p += 4;  /* cmp eax,[g_znear] */
    *p++ = 0x7D; *p++ = 0x05;                                  /* jge +5 */
    *p++ = 0xA1; Put32(p, (unsigned int)(UINT_PTR)&g_znear); p += 4;               /* mov eax,[g_znear] */
    *p++ = 0xA3; Put32(p, (unsigned int)(UINT_PTR)&g_zdiv); p += 4;                /* mov [g_zdiv],eax */
    for (i = 0; i < 2; i++) {
        *p++ = 0xA1; Put32(p, view[i]); p += 4;                /* mov eax,[V] */
        *p++ = 0xF7; *p++ = 0x2D;                              /* imul dword [g_hx or g_hy] */
        Put32(p, (unsigned int)(UINT_PTR)(i ? &g_hy : &g_hx)); p += 4;
        *p++ = 0xF7; *p++ = 0x3D; Put32(p, (unsigned int)(UINT_PTR)&g_zdiv); p += 4;  /* idiv dword [g_zdiv] */
        *p++ = 0xA3; Put32(p, scr[i]); p += 4;                 /* mov [S],eax */
    }
    *p++ = 0x5A;                                               /* pop edx */
    *p++ = 0xA1; Put32(p, VIEW_Y); p += 4;                     /* eax = VY, as the game's code leaves it */
    *p++ = 0xC3;
    *mem = p;
    n = Find("near branch", pat, 20, -1, PROJ_SITES, at);
    for (i = 0; i < n; i++)
        QueueCall(at[i], s, 20);
}

/* The six places that store the screen centre store centre * S. */
static void QueueCentre(unsigned char **mem)
{
    static const unsigned int sites[6] = {0x40EEB2, 0x40EEC0, 0x494C13, 0x494C1B, 0x49B973, 0x49B97B};
    unsigned char *stub[2], *p = *mem;
    unsigned int i;
    for (i = 0; i < 2; i++) {
        stub[i] = p;
        *p++ = 0x50;                                           /* push eax */
        *p++ = 0x6B; *p++ = 0xC0; *p++ = SUBPIXEL;             /* imul eax,eax,S */
        *p++ = 0xA3; Put32(p, i ? CENTRE_Y : CENTRE_X); p += 4;
        *p++ = 0x58;                                           /* pop eax */
        *p++ = 0xC3;
    }
    *mem = p;
    for (i = 0; i < 6; i++) {
        unsigned char orig[5] = {0xA3};
        Put32(orig + 1, i & 1 ? CENTRE_Y : CENTRE_X);
        if (memcmp((const void *)(UINT_PTR)sites[i], orig, sizeof orig)) {
            if (!g_bad) g_bad = "screen centre";
        } else
            QueueCall(sites[i], stub[i & 1], 5);
    }
}

/* Clamps of SX and SY to +-0x400: cmp and mov, 164 of each for both bounds. */
static void QueueClamps(void)
{
    static const unsigned int var[2] = {SCR_SX, SCR_SY};
    unsigned char pat[10];
    unsigned int at[164], i, n;
    int v, hi, mov;
    for (v = 0; v < 2; v++)
        for (hi = 0; hi < 2; hi++)
            for (mov = 0; mov < 2; mov++) {
                int bound = hi ? 0x400 : -0x400;
                Absolute(pat, mov ? 0xC7 : 0x81, mov ? 0x05 : 0x3D, var[v], bound);
                n = Find("screen clamp", pat, 10, -1, 164, at);
                for (i = 0; i < n; i++)
                    Queue32(at[i] + 6, (unsigned int)(bound * SUBPIXEL));
            }
}

/* Off-screen rejects on the three vertices: ">= 320+70 / 256+70" (imm32) and "<= -70" (imm8, which -70 * S does
 * not fit: the compare moves into a thunk; ret keeps the flags). The fourth vertex of a quad is projected only after
 * them, so a quad with nothing but that corner on the screen was dropped: a hole, mostly in the ground at the bottom
 * edge, where perspective puts the other three far below. The margin of 70 units is now REJECT_MARGIN (still inside
 * the +-0x400 clamp, so a polygon far off the screen is still rejected); the renderer clips what is left over. */
#define REJECT_MARGIN 512
static void QueueRejects(unsigned char **mem)
{
    static const unsigned int var[2][3] = {{0x00AE58F8u, 0x00AE58FCu, 0x00AE58F0u},
                                           {0x00AE5908u, 0x00AE590Cu, 0x00AE5900u}};
    unsigned char pat[10], *p = *mem, *thunk;
    unsigned int at[39], i, n;
    int axis, v;
    for (axis = 0; axis < 2; axis++)
        for (v = 0; v < 3; v++) {
            int size = axis ? 256 : 320, edge = size + 70;
            Absolute(pat, 0x81, 0x3D, var[axis][v], edge);
            n = Find("far edge reject", pat, 10, -1, 39, at);
            for (i = 0; i < n; i++)
                Queue32(at[i] + 6, (unsigned int)((size + REJECT_MARGIN) * SUBPIXEL));

            thunk = p;
            Absolute(p, 0x81, 0x3D, var[axis][v], -REJECT_MARGIN * SUBPIXEL);
            p[10] = 0xC3;
            p += 11;
            Absolute(pat, 0x83, 0x3D, var[axis][v], 0);
            pat[6] = (unsigned char)-70;
            n = Find("near edge reject", pat, 7, -1, 39, at);
            for (i = 0; i < n; i++)
                QueueCall(at[i], thunk, 7);
        }
    *mem = p;
}

/* Second clamp family, on the locals unpacked from a primitive (subdivided polygons): x to -160..480, y to
 * -160..416 (FineSubdivision: -0x400..0x400); cmp and mov, the local's displacement varies. */
static void QueueLocalClamps(void)
{
    static const struct { int value; unsigned int count; } c[3] = {{0x1E0, 36}, {0x1A0, 36}, {-0xA0, 72}};
    unsigned char pat[7];
    unsigned int at[72], i, n;
    int k, mov, v;
    for (k = 0; k < 3; k++)
        for (mov = 0; mov < 2; mov++) {
            pat[0] = mov ? 0xC7 : 0x81;
            pat[1] = mov ? 0x45 : 0x7D;
            pat[2] = 0;
            Put32(pat + 3, (unsigned int)c[k].value);
            n = Find("primitive clamp", pat, 7, 2, c[k].count, at);
            /* fine subdivision: as far as whole polygons go, so a cell's edges are not bent */
            v = g_finesub ? (c[k].value > 0 ? 0x400 : -0x400) : c[k].value;
            for (i = 0; i < n; i++)
                Queue32(at[i] + 3, (unsigned int)(v * SUBPIXEL));
        }
}

/* The quad on-screen test (0x406530) compares the packed coordinates with width << 16 and height << 16. */
static void QueueBounds(void)
{
    static const unsigned char orig[2][11] = {
        {0x8B, 0x45, 0xBC, 0xC1, 0xE0, 0x10, 0xA3, 0x58, 0x23, 0x4A, 0x00},
        {0x8B, 0x45, 0xC0, 0xC1, 0xE0, 0x10, 0xA3, 0x5C, 0x23, 0x4A, 0x00}};
    static const unsigned char shift = 16 + SUB_BITS;
    int i;
    for (i = 0; i < 2; i++) {
        unsigned int at = 0x40CE0D + i * sizeof orig[0];
        if (memcmp((const void *)(UINT_PTR)at, orig[i], sizeof orig[i])) {
            if (!g_bad) g_bad = "quad bounds";
        } else
            Queue(at + 5, &shift, 1);
    }
}

/* Queue "bytes" at "at" if the game's code there is "orig". */
static void QueueIf(const char *what, unsigned int at, const void *orig, const void *bytes, int len)
{
    if (memcmp((const void *)(UINT_PTR)at, orig, len)) {
        if (!g_bad) g_bad = what;
    } else
        Queue(at, bytes, len);
}

/* The instructions that read the camera struct's screen centre (+0xB8, +0xBC) or H (+0xC0) for something drawn in
 * the 3D lists: each calls a stub that does the same with S times the value. The camera itself keeps the original
 * values (culling and level of detail read them); H is taken from g_hy, which a widened field of view shortens.
 * op: 0x8B mov, 0x03 add, 0x2B sub, 0xAF imul (0F AF). */
static void QueueCameraReads(unsigned char **mem)
{
    static const struct { unsigned int at; unsigned char op, modrm, field; } site[] = {
        /* sky: vertex + centre */
        {0x427DAA, 0x03, 0x81, 0xBC}, {0x427DC1, 0x03, 0x8A, 0xB8}, {0x427DEB, 0x03, 0x81, 0xBC},
        {0x427E03, 0x03, 0x8A, 0xB8}, {0x427E27, 0x03, 0x81, 0xBC}, {0x427E3F, 0x03, 0x8A, 0xB8},
        {0x427E69, 0x03, 0x81, 0xBC}, {0x427E81, 0x03, 0x8A, 0xB8},
        /* particle and flare sizes: size * H / z */
        {0x464CE1, 0x8B, 0x80, 0xC0}, {0x4650CD, 0x8B, 0x80, 0xC0}, {0x4654EE, 0x8B, 0x80, 0xC0},
        {0x4658A5, 0x8B, 0x80, 0xC0}, {0x46600A, 0xAF, 0x81, 0xC0}, {0x466025, 0xAF, 0x81, 0xC0},
        {0x466B86, 0xAF, 0x81, 0xC0}, {0x466BA1, 0xAF, 0x81, 0xC0},
        /* flare: its parts are placed from the centre */
        {0x468A72, 0x2B, 0x81, 0xB8}, {0x468A86, 0x2B, 0x81, 0xBC}, {0x468AC0, 0x8B, 0x89, 0xB8},
        {0x468AE2, 0x8B, 0x89, 0xBC}, {0x468B40, 0x03, 0x81, 0xB8}, {0x468B56, 0x03, 0x81, 0xBC},
        {0x468BBA, 0x03, 0x81, 0xB8}, {0x468BD5, 0x03, 0x81, 0xBC}, {0x468C3F, 0x8B, 0x89, 0xB8},
        {0x468C61, 0x8B, 0x89, 0xBC},
        /* light trail: projects its previous point itself (H for y, centre) */
        {0x46438F, 0x8B, 0x80, 0xC0}, {0x46439D, 0x8B, 0x80, 0xB8}, {0x4643AB, 0x8B, 0x80, 0xBC},
    };
    unsigned char *p = *mem;
    unsigned int i;
    for (i = 0; i < sizeof site / sizeof *site; i++) {
        unsigned char orig[7], *o = orig, *stub = p;
        int base = site[i].modrm & 7, reg = (site[i].modrm >> 3) & 7, len;
        if (site[i].op == 0xAF) *o++ = 0x0F;
        *o++ = site[i].op;
        *o++ = site[i].modrm;
        Put32(o, site[i].field);
        len = (int)(o + 4 - orig);
        if (site[i].field == 0xC0) {                           /* H: g_hy, S times 160 or less (field of view) */
            if (site[i].op == 0xAF) *p++ = 0x0F;
            *p++ = site[i].op;
            *p++ = 0x05 | reg << 3;                            /* mov / imul reg,[g_hy] */
            Put32(p, (unsigned int)(UINT_PTR)&g_hy); p += 4;
        } else if (site[i].op == 0x03 || site[i].op == 0x2B) {
            *p++ = 0x50 + base;                                /* push base */
            *p++ = 0x8B; *p++ = 0x80 | base << 3 | base;       /* mov base,[base+field] */
            Put32(p, site[i].field); p += 4;
            *p++ = 0xC1; *p++ = 0xE0 | base; *p++ = SUB_BITS;  /* shl base,3 */
            *p++ = site[i].op; *p++ = 0xC0 | reg << 3 | base;  /* add/sub reg,base */
            *p++ = 0x58 + base;                                /* pop base */
        } else {
            memcpy(p, orig, len); p += len;                    /* mov reg,[base+field] */
            *p++ = 0xC1; *p++ = 0xE0 | reg; *p++ = SUB_BITS;   /* shl reg,3 */
        }
        *p++ = 0xC3;
        if (memcmp((const void *)(UINT_PTR)site[i].at, orig, len)) {
            if (!g_bad) g_bad = "camera read";
        } else
            QueueCall(site[i].at, stub, len);
    }
    *mem = p;
}

/* The other screen units of the 3D lists. */
static void QueueScreenUnits(unsigned char **mem)
{
    /* sky: "sar [VX or VY],12" after the roll rotation keeps SUB_BITS of the fraction (4 vertices) */
    static const unsigned int sky[4] = {0x427A18, 0x427B07, 0x427BF7, 0x427D0B};
    static const unsigned char line_orig[9] = {0xA1, 0xA0, 0xC7, 0x89, 0x00, 0x66, 0xFF, 0x40, 0x10};
    static const unsigned char trail_orig[7] = {0x8B, 0x45, 0xB0, 0x0F, 0xAF, 0x45, 0xA4};
    static const unsigned char six[5] = {0xB9, 6, 0, 0, 0}, six_s[5] = {0xB9, 6 * SUBPIXEL, 0, 0, 0};
    static const unsigned char far_orig[5] = {0x3D, 0x00, 0x02, 0, 0}, far_s[5] = {0x3D, 0, 0x02 * SUBPIXEL, 0, 0};
    static const unsigned char len_orig[4] = {0x83, 0x7D, 0xBC, 8}, len_s[4] = {0x83, 0x7D, 0xBC, 8 * SUBPIXEL};
    static const unsigned char head_x[4] = {0xC1, 0x65, 0xA4, 2}, head_x_s[4] = {0xC1, 0x65, 0xA4, 2 + SUB_BITS};
    static const unsigned char head_y[4] = {0xC1, 0x65, 0xA0, 2}, head_y_s[4] = {0xC1, 0x65, 0xA0, 2 + SUB_BITS};
    static const unsigned char width[3] = {0xC1, 0xE0, 8}, width_s[3] = {0xC1, 0xE0, 8 + SUB_BITS};
    unsigned char orig[7] = {0xC1, 0x3D}, bytes[7], *p = *mem;
    unsigned int i;

    for (i = 0; i < 8; i++) {
        unsigned int at = sky[i / 2] + (i & 1) * 7;
        Put32(orig + 2, i & 1 ? VIEW_Y : VIEW_X);
        orig[6] = 12;
        memcpy(bytes, orig, 7);
        bytes[6] = 12 - SUB_BITS;
        QueueIf("sky rotation", at, orig, bytes, 7);
    }

    /* sprites drawn as fans: segments = size / 6 + 8, the size now S times larger */
    QueueIf("sprite segments", 0x465124, six, six_s, 5);
    QueueIf("sprite segments", 0x465545, six, six_s, 5);

    /* a spark line of no length is made one original unit long */
    if (memcmp((const void *)0x4673A8, line_orig, sizeof line_orig)) {
        if (!g_bad) g_bad = "spark line";
    } else {
        QueueCall(0x4673A8, p, sizeof line_orig);
        memcpy(p, line_orig, 5); p += 5;                       /* mov eax,[primitive] */
        *p++ = 0x66; *p++ = 0x83; *p++ = 0x40; *p++ = 0x10; *p++ = SUBPIXEL;   /* add word [eax+0x10],S */
        *p++ = 0xC3;
    }

    /* light trail: its x takes the projection's H for x (Hor+ too), lengths and width S times larger */
    if (memcmp((const void *)0x4643FE, trail_orig, sizeof trail_orig)) {
        if (!g_bad) g_bad = "light trail";
    } else {
        QueueCall(0x4643FE, p, sizeof trail_orig);
        *p++ = 0xA1; Put32(p, (unsigned int)(UINT_PTR)&g_hx); p += 4;   /* mov eax,[g_hx] */
        memcpy(p, trail_orig + 3, 4); p += 4;                  /* imul eax,[x] */
        *p++ = 0xC3;
    }
    QueueIf("light trail", 0x464451, far_orig, far_s, 5);
    QueueIf("light trail", 0x464464, far_orig, far_s, 5);
    QueueIf("light trail", 0x4644C3, len_orig, len_s, 4);
    QueueIf("light trail", 0x464839, len_orig, len_s, 4);
    QueueIf("light trail", 0x4644E7, head_x, head_x_s, 4);
    QueueIf("light trail", 0x4644EB, head_y, head_y_s, 4);
    QueueIf("light trail", 0x464866, width, width_s, 3);
    QueueIf("light trail", 0x464873, width, width_s, 3);
    *mem = p;
}

/* k: the wide screen's widening of x, 1 without it. */
static int PatchSubpixel(int wide, float k)
{
    unsigned char *stubs, *p;
    unsigned int i;
    DWORD old;
    stubs = p = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stubs) {
        g_bad = "no memory";
        return 0;
    }
    QueueProjection(wide);
    QueueNear(&p);
    QueueCentre(&p);
    QueueClamps();
    QueueRejects(&p);
    QueueLocalClamps();
    QueueBounds();
    QueueCameraReads(&p);
    QueueScreenUnits(&p);
    if (!Calls(0x40B6EC, DRAW_OTAG) || !Calls(0x40B743, DRAW_OTAG))
        if (!g_bad) g_bad = "3D list calls";
    if (!g_bad && !VirtualProtect((void *)CODE_FIRST, CODE_END - CODE_FIRST, PAGE_EXECUTE_READWRITE, &old))
        g_bad = "code not writable";
    if (g_bad) {
        VirtualFree(stubs, 0, MEM_RELEASE);
        return 0;
    }
    for (i = 0; i < g_npatch; i++)
        memcpy((void *)(UINT_PTR)g_patch[i].at, g_patch[i].bytes, g_patch[i].len);
    VirtualProtect((void *)CODE_FIRST, CODE_END - CODE_FIRST, old, &old);
    g_hx = (int)(160.0f * SUBPIXEL / k + 0.5f);
    g_hy = 160 * SUBPIXEL;
    if (g_finesub) {
        g_cell_lo = -CLAMP_ALL;
        g_cell_hi_x = g_cell_hi_y = CLAMP_ALL;
    }
    HookCall(0x40B6EC, DRAW_OTAG, (const void *)DrawOTag3D);
    HookCall(0x40B743, DRAW_OTAG, (const void *)DrawOTag3D);
    FlushInstructionCache(GetCurrentProcess(), (void *)CODE_FIRST, CODE_END - CODE_FIRST);
    FlushInstructionCache(GetCurrentProcess(), stubs, 4096);
    return 1;
}

/* Which input globals the projection ending at "at" rotated: those of the last "imul reg,[V0, V1 or V2 x]". */
static int InputSet(unsigned int at)
{
    static const unsigned int x[3] = {0x00AE5928u, 0x00AE5920u, 0x00AE5924u};
    const unsigned char *a;
    int i;
    for (a = (const unsigned char *)(UINT_PTR)at - 7; a > (const unsigned char *)(UINT_PTR)at - 0x200; a--)
        if (a[0] == 0x0F && a[1] == 0xAF && (a[2] & 0xC7) == 0x05)
            for (i = 0; i < 3; i++)
                if (!memcmp(a + 3, &x[i], 4))
                    return i;
    return -1;
}

/* The end of every projection, "mov eax,[CY]; add [SY],eax" (the x add comes just before), calls a stub that does
 * the same and then ProjectionEnd (fine camera and subdivision, depth), one stub per input set. The next instruction
 * is a compare: the flags do not matter. */
static int PatchProjectionEnd(void)
{
    static const unsigned char pat[11] = {0xA1, 0xCC, 0x58, 0xAE, 0x00, 0x01, 0x05, 0x04, 0x59, 0xAE, 0x00};
    unsigned int at[PROJ_SITES], i, unknown = 0;
    unsigned char *stubs, *stub[4], *p;
    int rel, set;
    DWORD old;
    g_bad = NULL;
    if (!Find("projection end", pat, sizeof pat, -1, PROJ_SITES, at))
        return 0;
    stubs = p = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stubs || !VirtualProtect((void *)CODE_FIRST, CODE_END - CODE_FIRST, PAGE_EXECUTE_READWRITE, &old)) {
        g_bad = "code memory";
        return 0;
    }
    for (set = -1; set < 3; set++) {
        stub[set + 1] = p;
        memcpy(p, pat, sizeof pat); p += sizeof pat;
        *p++ = 0x60;                                               /* pushad */
        *p++ = 0x6A; *p++ = (unsigned char)set;                    /* push set */
        *p++ = 0xE8;                                               /* call ProjectionEnd */
        rel = (int)((UINT_PTR)ProjectionEnd - (UINT_PTR)(p + 4));
        memcpy(p, &rel, 4); p += 4;
        *p++ = 0x83; *p++ = 0xC4; *p++ = 0x04;                     /* add esp,4 */
        *p++ = 0x61;                                               /* popad */
        *p++ = 0xC3;
    }
    g_npatch = 0;
    for (i = 0; i < PROJ_SITES; i++) {
        set = InputSet(at[i]);
        if (set < 0) unknown++;
        QueueCall(at[i], stub[set + 1], sizeof pat);
    }
    for (i = 0; i < g_npatch; i++)
        memcpy((void *)(UINT_PTR)g_patch[i].at, g_patch[i].bytes, g_patch[i].len);
    VirtualProtect((void *)CODE_FIRST, CODE_END - CODE_FIRST, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)CODE_FIRST, CODE_END - CODE_FIRST);
    FlushInstructionCache(GetCurrentProcess(), stubs, 4096);
    if (unknown)
        Log("Fine subdivision: the vertex of %u projections not identified, those keep whole view units", unknown);
    return 1;
}

/* The six subdividers: each is called once, with 13 arguments of which the 12th points to the parent's u, v (read
 * at "reads": "mov eax,[ebp+0x34]; mov eax,[eax]"), and adds its cells with AddPrim. All 16 calls or none. Each call
 * goes through a stub: SubBegin, the subdivider with a copy of the 13 arguments, SubEnd. */
/* The whole of FUN_00407EC9 jumps to AddPrim (see "Own depths"). */
static int PatchAddPrim(void)
{
    static const unsigned char orig[41] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04, 0x53, 0x56, 0x57, 0x8B, 0x45, 0x08, 0x8B,
                                           0x00, 0x89, 0x45, 0xFC, 0x8B, 0x45, 0x0C, 0x83, 0xC8, 0x01, 0x8B, 0x4D, 0x08,
                                           0x89, 0x01, 0x8B, 0x45, 0xFC, 0x8B, 0x4D, 0x0C, 0x89, 0x01, 0x5F, 0x5E, 0x5B,
                                           0xC9, 0xC3};
    unsigned char code[5] = {0xE9};
    int rel = (int)((UINT_PTR)AddPrim - (ADD_PRIM + 5));
    DWORD old;
    if (memcmp((const void *)ADD_PRIM, orig, sizeof orig) ||
        !VirtualProtect((void *)ADD_PRIM, 5, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel, 4);
    memcpy((void *)ADD_PRIM, code, 5);
    VirtualProtect((void *)ADD_PRIM, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)ADD_PRIM, 5);
    return 1;
}

static int PatchCells(void)
{
    static const struct { unsigned int call, target, reads; } sub[6] = {
        {0x410BB8, 0x415AA4, 0x416021}, {0x411BB5, 0x4179EA, 0x418200}, {0x412BF6, 0x41A7CE, 0x41AFE7},
        {0x413C42, 0x41D391, 0x41DDF5}, {0x414B26, 0x41F95F, 0x42073E}, {0x415A3D, 0x423056, 0x423E2F}};
    static const unsigned int add[10] = {0x4179CC, 0x419BD8, 0x41A7B0, 0x41C79B, 0x41D373,
                                         0x41F941, 0x4222BB, 0x423038, 0x4259AC, 0x426729};
    static const unsigned char args[3] = {0x83, 0xC4, 0x34}, reads[5] = {0x8B, 0x45, 0x34, 0x8B, 0x00};
    static const unsigned char push_arg[4] = {0xFF, 0x74, 0x24, 0x34};           /* push dword [esp+0x34] */
    unsigned char *stubs, *p;
    unsigned int i;
    int rel;
    for (i = 0; i < 6; i++)
        if (!Calls(sub[i].call, sub[i].target) || memcmp((const void *)(UINT_PTR)(sub[i].call + 5), args, sizeof args) ||
            memcmp((const void *)(UINT_PTR)sub[i].reads, reads, sizeof reads))
            return 0;
    for (i = 0; i < 10; i++)
        if (!Calls(add[i], ADD_PRIM))
            return 0;
    stubs = p = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stubs)
        return 0;
    for (i = 0; i < 6; i++) {
        unsigned char *stub = p;
        unsigned int k;
        *p++ = 0x8D; *p++ = 0x44; *p++ = 0x24; *p++ = 0x04;        /* lea eax,[esp+4]: the arguments */
        *p++ = 0x50;                                               /* push eax */
        *p++ = 0x6A; *p++ = (unsigned char)i;                      /* push number */
        *p++ = 0xE8;                                               /* call SubBegin */
        rel = (int)((UINT_PTR)SubBegin - (UINT_PTR)(p + 4));
        memcpy(p, &rel, 4); p += 4;
        *p++ = 0x83; *p++ = 0xC4; *p++ = 0x08;                     /* add esp,8 */
        for (k = 0; k < 13; k++) {                                 /* the 13th first */
            memcpy(p, push_arg, sizeof push_arg); p += sizeof push_arg;
        }
        *p++ = 0xE8;                                               /* call the subdivider */
        rel = (int)(sub[i].target - (UINT_PTR)(p + 4));
        memcpy(p, &rel, 4); p += 4;
        memcpy(p, args, sizeof args); p += sizeof args;            /* add esp,0x34 */
        *p++ = 0xE9;                                               /* jmp SubEnd, which returns to the game */
        rel = (int)((UINT_PTR)SubEnd - (UINT_PTR)(p + 4));
        memcpy(p, &rel, 4); p += 4;
        if (!HookCall(sub[i].call, sub[i].target, stub))
            return 0;                                              /* the hooked ones pass through: not ready */
    }
    FlushInstructionCache(GetCurrentProcess(), stubs, 4096);
    for (i = 0; i < 10; i++)
        if (!HookCall(add[i], ADD_PRIM, (const void *)AddCell))
            return 0;
    return 1;
}

static int PatchFineCamera(void)
{
    int i;
    for (i = 0; i < 9; i++)
        if (!Calls(g_fine_site[i].at, GTE_ROTATE))
            return 0;
    for (i = 0; i < 9; i++)
        if (!HookCall(g_fine_site[i].at, GTE_ROTATE, (const void *)FineRotateEntry))
            return 0;                    /* the hooked ones work on their own */
    return 1;
}

static int PatchSteadyCamera(void)
{
    if (!Calls(SKY_CALL, SKY_DRAW) || !Calls(DRAWN_CALL, DRAWN_NEXT))
        return 0;
    /* the restoring end first: alone it does nothing */
    return HookCall(DRAWN_CALL, DRAWN_NEXT, (const void *)SteadyDrawn) &&
           HookCall(SKY_CALL, SKY_DRAW, (const void *)SteadySky);
}

static int PatchSteadyCars(void)
{
    static const unsigned int site[4] = {0x40F1F4, 0x40F21C, 0x40F28D, 0x40F308};
    int i;
    for (i = 0; i < 4; i++)
        if (!Calls(site[i], CAR_DRAW))
            return 0;
    for (i = 0; i < 4; i++)
        if (!HookCall(site[i], CAR_DRAW, (const void *)SteadyCar))
            return 0;                    /* the hooked ones work on their own */
    return 1;
}

/* At the four places of the two ground callers where a triangle facing away is left out unless the level is 0x67,
 * "cmp level,0x67; je keep" jumps always. */
static int PatchBothHalves(void)
{
    static const unsigned int at[4] = {0x41189B, 0x411995, 0x412898, 0x4129A3};
    static const unsigned int keep[4] = {0x411984, 0x411A7E, 0x412992, 0x412A9D};
    static const unsigned char level[7] = {0x83, 0x3D, 0xC0, 0x00, 0x4A, 0x00, 0x67};
    int i;
    for (i = 0; i < 4; i++) {
        const unsigned char *je = (const unsigned char *)(UINT_PTR)at[i];
        if (memcmp(je - sizeof level, level, sizeof level) || je[0] != 0x0F || je[1] != 0x84 ||
            at[i] + 6 + *(const int *)(je + 2) != keep[i])
            return 0;
    }
    for (i = 0; i < 4; i++) {
        unsigned char code[6] = {0xE9, 0, 0, 0, 0, 0x90};
        int rel = (int)(keep[i] - (at[i] + 5));
        DWORD old;
        if (!VirtualProtect((void *)(UINT_PTR)at[i], sizeof code, PAGE_EXECUTE_READWRITE, &old))
            return 0;                    /* the patched ones work on their own */
        memcpy(code + 1, &rel, 4);
        memcpy((void *)(UINT_PTR)at[i], code, sizeof code);
        VirtualProtect((void *)(UINT_PTR)at[i], sizeof code, old, &old);
        FlushInstructionCache(GetCurrentProcess(), (void *)(UINT_PTR)at[i], sizeof code);
    }
    return 1;
}

/* All the hooks of the interpolation, or none. */
static int PatchInterpolation(void)
{
    static const struct { unsigned int at, target; void (*to)(void); } sound[9] = {
        {0x40F81D, 0x45CECD, Sound1}, {0x40F93F, 0x45CECD, Sound1}, {0x40FA4E, 0x45CECD, Sound1},
        {0x40FA11, 0x45CF25, Sound2}, {0x40FACC, 0x45CF25, Sound2}, {0x40FBD2, 0x45CF25, Sound2},
        {0x40F8A0, 0x45D2FA, Sound3}, {0x40F923, 0x45D505, Sound4}, {0x40FB4F, 0x45D505, Sound4}};
    static const unsigned int wait[3] = {0x40B5F9, 0x40B615, 0x40B624};
    static const struct { unsigned int at, target; } check[] = {
        {0x40A6F1, WORLD_DRAW}, {0x40A722, EFFECTS_DRAW}, {0x409F33, CLEAR_OT}, {0x40B6CE, PUT_DRAW_ENV},
        {0x40B771, PRESENT_BATCH}, {0x47F560, 0x480350},
        {0x492C15, 0x404760}};
    unsigned int i, walk2d;
    for (i = 0; i < 9; i++)
        if (!Calls(sound[i].at, sound[i].target))
            return 0;
    for (i = 0; i < 3; i++)
        if (!Calls(wait[i], FRAME_WAIT))
            return 0;
    for (i = 0; i < sizeof check / sizeof *check; i++)
        if (!Calls(check[i].at, check[i].target))
            return 0;
    g_before = VirtualAlloc(NULL, 2 * STATE_MAX, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_before)
        return 0;
    g_after = g_before + STATE_MAX;
    walk2d = g_narrow2d ? (unsigned int)(UINT_PTR)DrawOTag2D : DRAW_OTAG;
    if (!Calls(SHOW_CALL, PUT_DISP_ENV) || !Calls(WALK_2D_CALL, walk2d) ||
        !HookCall(SHOW_CALL, PUT_DISP_ENV, (const void *)ShowFrame) ||    /* both pass through until FrameWait */
        !HookCall(WALK_2D_CALL, walk2d, (const void *)ShownOTag2D))
        return 0;
    for (i = 0; i < 9; i++)
        if (!HookCall(sound[i].at, sound[i].target, (const void *)sound[i].to))
            return 0;                    /* the hooked ones pass through outside intermediate frames */
    for (i = 0; i < 3; i++)
        if (!HookCall(wait[i], FRAME_WAIT, (const void *)FrameWait))
            return 0;                    /* g_interp_ok stays 0: the hooked ones only wait */
    return 1;
}

static int On(const char *key)      /* an on/off key, off by default */
{
    char v[8];
    GetPrivateProfileStringA("BuggyTweaks", key, "off", v, sizeof v, g_ini);
    return lstrcmpiA(v, "on") == 0;
}

static int Wanted(const char *key)  /* an on/off key, on by default */
{
    char v[8];
    GetPrivateProfileStringA("BuggyTweaks", key, "on", v, sizeof v, g_ini);
    return lstrcmpiA(v, "off") != 0;
}

static int Renderer3dfx(void)       /* config.dat, first dword: 0 software, 1 Direct3D, 2 PowerVR, 3 3dfx */
{
    char path[MAX_PATH], *s;
    DWORD renderer = 0;
    FILE *f;
    strcpy(path, g_ini);
    s = strrchr(path, '\\');
    if (!s || (size_t)(s - path) + sizeof "\\config.dat" > sizeof path) return 0;
    strcpy(s + 1, "config.dat");
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fread(&renderer, sizeof renderer, 1, f) != 1) renderer = 0;
    fclose(f);
    return renderer == 3;
}

#define IAT_SUSPEND   0x00AE6430u   /* bug.exe's import slot for KERNEL32!SuspendThread */
#define WORKER_PUSH   0x0049189Du   /* imm32 of "push 0x491210" (the worker's start routine) */
#define WORKER_START  0x00491210u
static volatile LONG g_worker_running;

unsigned __stdcall __attribute__((force_align_arg_pointer)) WorkerStart(void *arg)
{
    InterlockedExchange(&g_worker_running, 1);   /* past Wine's thread start-up: the loader lock is free */
    return ((unsigned (__stdcall *)(void *))WORKER_START)(arg);
}

static DWORD WINAPI SafeSuspend(HANDLE thread)
{
    int i;
    for (i = 0; i < 1000 && !g_worker_running; i++)
        Sleep(1);
    return SuspendThread(thread);
}

static int PatchWorker(void)
{
    void **slot = (void **)IAT_SUSPEND;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SuspendThread") ||
        !PatchImm32(WORKER_PUSH, WORKER_START, (unsigned int)(UINT_PTR)WorkerStart) ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    *slot = (void *)SafeSuspend;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

static int PatchByte(unsigned int at, unsigned char expect, unsigned char value)
{
    DWORD old;
    if (*(volatile unsigned char *)at != expect || !VirtualProtect((void *)at, 1, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    *(volatile unsigned char *)at = value;
    VirtualProtect((void *)at, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)at, 1);
    return 1;
}

static int PatchLimiter(void)
{
    static const unsigned char orig[6] = {0x8B, 0x3D, 0x08, 0x64, 0xAE, 0x00};
    unsigned char code[10] = {0xE8, 0, 0, 0, 0, 0xE9, 0, 0, 0, 0};
    int rel1 = (int)((UINT_PTR)Timing - (LIMIT_WAIT + 5)), rel2 = (int)(LIMIT_AFTER - (LIMIT_WAIT + 10));
    DWORD old;
    if (memcmp((void *)LIMIT_WAIT, orig, sizeof orig) || !VirtualProtect((void *)LIMIT_WAIT, 10, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel1, 4);
    memcpy(code + 6, &rel2, 4);
    memcpy((void *)LIMIT_WAIT, code, sizeof code);
    VirtualProtect((void *)LIMIT_WAIT, 10, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)LIMIT_WAIT, 10);
    return 1;
}

/* Settings that change while the game runs, the pause menu's page and the INI (see Pause menu at the top). */
static int g_speed_ok, g_camera_ok, g_cars_ok, g_interp_ok, g_fov_ok;

/* The value of "key" in [BuggyTweaks] replaced in the INI text "in" (n bytes), everything else byte for byte; a
 * missing key is added after the section's last line. Returns the new length, -1 if it does not fit. */
static int IniEdit(const char *in, int n, const char *key, const char *value, char *out, int cap)
{
    const char *const section = "[BuggyTweaks]";
    int at = n >= 3 && !memcmp(in, "\xEF\xBB\xBF", 3) ? 3 : 0;
    int inside = 0, found = 0, after = -1, klen = (int)strlen(key), vlen = (int)strlen(value), from = 0, to = 0, len;
    const char *nl = memchr(in, '\n', n);
    const char *eol = !nl || (nl > in && nl[-1] == '\r') ? "\r\n" : "\n";
    while (at < n && !found) {
        const char *end = memchr(in + at, '\n', n - at);
        int next = end ? (int)(end - in) + 1 : n, stop = end ? (int)(end - in) : n, i = at;
        if (stop > at && in[stop - 1] == '\r')
            stop--;
        while (i < stop && (in[i] == ' ' || in[i] == '\t'))
            i++;
        if (i < stop && in[i] == '[') {
            inside = stop - i >= (int)strlen(section) && !_strnicmp(in + i, section, strlen(section));
            if (inside)
                after = next;
        } else if (inside && i < stop && in[i] != ';') {
            after = next;
            if (stop - i > klen && !_strnicmp(in + i, key, klen)) {
                int j = i + klen;
                while (j < stop && (in[j] == ' ' || in[j] == '\t'))
                    j++;
                if (j < stop && in[j] == '=') {
                    j++;
                    while (j < stop && (in[j] == ' ' || in[j] == '\t'))
                        j++;
                    from = j;
                    to = stop;
                    found = 1;
                }
            }
        }
        at = next;
    }
    if (found) {
        int space = from == to && from > 0 && in[from - 1] == '=';     /* "Key =" with nothing after it */
        len = from + space + vlen + (n - to);
        if (len > cap)
            return -1;
        memcpy(out, in, from);
        if (space)
            out[from] = ' ';
        memcpy(out + from + space, value, vlen);
        memcpy(out + from + space + vlen, in + to, n - to);
        return len;
    }
    {
        char line[128];
        int pos = after < 0 ? n : after;
        int broken = pos > 0 && in[pos - 1] != '\n';
        int l = snprintf(line, sizeof line, "%s%s%s%s = %s%s", broken ? eol : "", after < 0 ? section : "",
                         after < 0 ? eol : "", key, value, eol);
        if (l < 0 || l >= (int)sizeof line || n + l > cap)
            return -1;
        memcpy(out, in, pos);
        memcpy(out + pos, line, l);
        memcpy(out + pos + l, in + pos, n - pos);
        return n + l;
    }
}

#define INI_MAX       65536

static void IniSet(const char *key, const char *value)
{
    static char in[INI_MAX], out[INI_MAX + 256];
    char tmp[MAX_PATH + 8];
    FILE *f = fopen(g_ini, "rb");
    int n = 0, len, ok;
    if (f) {
        n = (int)fread(in, 1, sizeof in, f);
        fclose(f);
    }
    /* too long to be edited whole, or UTF-16: left alone */
    if (n >= INI_MAX || (n >= 2 && (unsigned char)in[0] == 0xFF && (unsigned char)in[1] == 0xFE)) {
        Log("INI: not written (%s = %s): too long or not an 8-bit text file", key, value);
        return;
    }
    len = IniEdit(in, n, key, value, out, sizeof out);
    snprintf(tmp, sizeof tmp, "%s.tmp", g_ini);
    f = len < 0 ? NULL : fopen(tmp, "wb");
    ok = f && fwrite(out, 1, len, f) == (size_t)len;
    if (f && fclose(f))
        ok = 0;
    if (ok && MoveFileExA(tmp, g_ini, MOVEFILE_REPLACE_EXISTING))
        Log("INI: %s = %s (pause menu)", key, value);
    else {
        DeleteFileA(tmp);
        Log("INI: %s = %s could not be written", key, value);
    }
}

static void IniSetInt(const char *key, int value)
{
    char v[16];
    snprintf(v, sizeof v, "%d", value);
    IniSet(key, v);
}

/* 1 if the INI file is not the one last seen (time or size), which it then is. */
static int IniChanged(void)
{
    static WIN32_FILE_ATTRIBUTE_DATA seen;
    WIN32_FILE_ATTRIBUTE_DATA now;
    if (!GetFileAttributesExA(g_ini, GetFileExInfoStandard, &now) ||
        (!CompareFileTime(&now.ftLastWriteTime, &seen.ftLastWriteTime) && now.nFileSizeLow == seen.nFileSizeLow))
        return 0;
    seen = now;
    return 1;
}

/* The display's rate from the two settings: interpolation only with 60 native frames; without the frame hooks, one
 * frame per step. */
static void SetRates(void)
{
    int fps = g_rate;
    if (g_interp_ok && g_native == 60 && g_wanted_fps > 60 && g_wanted_fps > g_rate)
        fps = g_wanted_fps;
    else if (g_interp_ok && g_native < g_rate)
        fps = g_native;
    if (fps == g_fps)
        return;
    g_fps = fps;
    g_icost.n = g_icost.at = 0;      /* costs of other spacings: measured anew */
    g_decay = 1.0;
}

/* INI NativeFPS (30, 35 or 60; others go to the nearest) and FrameRate (off or native = 60, or 75 to 360). */
static void ReadRates(void)
{
    char v[16];
    int fps = (int)GetPrivateProfileIntA("BuggyTweaks", "NativeFPS", 60, g_ini);
    g_native = fps < 33 ? 30 : fps < 48 ? 35 : 60;
    GetPrivateProfileStringA("BuggyTweaks", "FrameRate", "120", v, sizeof v, g_ini);
    fps = !_strnicmp(v, "off", 3) || !_strnicmp(v, "native", 6) ? 60 : atoi(v);
    g_wanted_fps = fps < 60 ? 60 : fps > 360 ? 360 : fps;
    SetRates();
}

static void SetSteadyCamera(int on)
{
    int i;
    on = on && g_camera_ok;
    if (on && !g_steadycam)          /* the poses from before it was off are of another place */
        for (i = 0; i < 2; i++)
            g_cam[i].have = 0;
    g_steadycam = on;
}

static void SetSteadyCars(int on)
{
    int i;
    on = on && g_cars_ok;
    if (on && !g_steadycars)
        for (i = 0; i < CAR_SLOTS; i++)
            g_car[i].have = 0;
    g_steadycars = on;
}

/* The INI's values that can change while running; on the game's thread, between frames. */
static void ApplyIni(void)
{
    int rate = g_rate;
    if (g_speed_ok)
        ReadIni();
    if (rate != g_rate)
        g_icost.n = g_icost.at = g_mcost.n = g_mcost.at = 0;
    ReadRates();
    SetSteadyCamera(Wanted("SteadyCamera"));
    SetSteadyCars(Wanted("SteadyCars"));
    g_depthbuf = g_persp && Wanted("DepthBuffer");
    g_zskip = Wanted("DepthSkip");
    g_sort = Wanted("SortByTexture");
    g_pause_music = On("PauseMusic");
    if (g_fov_ok)
        SetFov(ReadFov(), 0);
}

static void IniPoll(void)
{
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last < 1000)
        return;
    last = now;
    if (!IniChanged())
        return;
    ApplyIni();
    Log("INI read again: LogicRate %d, native %d, %d frames per second, steady camera %d, steady cars %d, "
        "depth buffer %d, sort %d, field of view %d (0 = auto), pause music %d", g_rate, g_native, g_fps, g_steadycam,
        g_steadycars, g_depthbuf, g_sort, g_fov, g_pause_music);
}

#define MENU_ITEM     0x004A23DCu   /* int: highlighted item of the pause menu, 1 to 6, 0 closed; 7: the mod's */
#define MENU_SLIDER   0x0089C2DCu   /* int: the volume slider is open */
#define MENU_CONFIRM  0x0089C2E0u   /* int: the quit question is open */
#define MENU_PULSE    0x004A240Cu   /* int: frame count of the menu's pulsing highlight */
#define LANGUAGE      0x004A2414u   /* int: En, Fr, De, Es, It, Pt */
#define KEY_UP        0x004A0258u   /* int: held now; the same of the frame before at +0x18 */
#define KEY_DOWN      0x004A025Cu
#define KEY_LEFT      0x004A0260u
#define KEY_RIGHT     0x004A0264u
#define KEY_ENTER     0x004A0268u
#define KEY_PAUSE     0x004A026Cu
#define KEY_BEFORE    0x18u
#define MENU_FRAME    0x00460768u   /* cdecl (split screen): the pause menu's frame */
#define MENU_TEXT     0x0045DC72u   /* cdecl, see Text */
#define MENU_PANEL    0x0045F638u   /* cdecl (x, y, width, height, r, g, b) */
#define MENU_SOUND    0x0045C4A5u   /* cdecl (bank, sound, pitch, left, right, loop) */
#define MENU_SINE     0x00493F30u   /* cdecl (angle, 4096 a turn): 4096 = 1 */
#define SPARKS_MOVE   0x0045DF31u   /* cdecl (): the menu's particles */
#define SPARKS_DRAW   0x0045E1C0u
#define SOUND_SELECT  0x2B
#define SOUND_MOVE    0x2C
#define MENU_WORD     0x0045DDD2u   /* cdecl (font, x, y, string number, ...): draws a line of the pause menu */

enum { O_FPS, O_INTERP, O_CAMERA, O_CARS, O_DEPTH, O_SORT, O_FOV, O_PAUSE, O_BACK, O_N };
static int g_page, g_row;           /* the mod's page is open, and its highlighted row */

/* The game's font has capitals without accents here (its small letters are its accented glyphs). */
static const char *const g_label[6][O_N] = {
    {"FPS", "INTERPOLATION", "STEADY CAMERA", "STEADY CARS", "DEPTH BUFFER", "SORT TEXTURES", "FIELD OF VIEW", "PAUSE MUSIC", "BACK"},
    {"FPS", "INTERPOLATION", "CAMERA STABLE", "VOITURES STABLES", "TAMPON Z", "TRI DES TEXTURES", "CHAMP DE VISION",
     "MUSIQUE EN PAUSE", "RETOUR"},
    {"FPS", "INTERPOLATION", "RUHIGE KAMERA", "RUHIGE AUTOS", "TIEFENPUFFER", "TEXTUREN SORT.", "SICHTFELD",
     "MUSIKPAUSE", "ZURUCK"},
    {"FPS", "INTERPOLACION", "CAMARA ESTABLE", "COCHES ESTABLES", "BUFFER DE PROF.", "ORDENAR TEXTURAS",
     "CAMPO DE VISION", "PAUSAR MUSICA", "VOLVER"},
    {"FPS", "INTERPOLAZIONE", "CAMERA STABILE", "AUTO STABILI", "BUFFER DI PROF.", "ORDINA TEXTURE", "CAMPO VISIVO",
     "PAUSA MUSICA", "INDIETRO"},
    {"FPS", "INTERPOLACAO", "CAMARA ESTAVEL", "CARROS ESTAVEIS", "BUFFER DE PROF.", "ORDENAR TEXTURAS",
     "CAMPO DE VISAO", "PAUSAR MUSICA", "VOLTAR"}};
static const char *const g_onoff[6][2] = {{"OFF", "ON"}, {"NON", "OUI"}, {"AUS", "EIN"}, {"NO", "SI"}, {"NO", "SI"},
                                          {"NAO", "SIM"}};

/* Shown after a value while it is the mod's default (it goes away when changed and comes back with it). */
static const char *const g_default[6] = {" (DEFAULT)", " (DEFAUT)", " (STANDARD)", " (POR DEFECTO)",
                                         " (PREDEFINITO)", " (PADRAO)"};

static inline int Word(unsigned int at) { return *(volatile int *)(UINT_PTR)at; }
static int Pressed(unsigned int key) { return Word(key) && !Word(key + KEY_BEFORE); }

static void Sound(int id)
{
    ((void (__cdecl *)(int, int, int, int, int, int))MENU_SOUND)(0xF, id, 0x1000, 0x2000, 0x2000, 0);
}

/* A line centred at x, y of the 320 x 256 screen; font 0 small (proportional), 1 the titles'. Returns its width.
 * The game's drawing lists show what was added last behind: texts first, then their panel. */
static int Text(int font, int x, int y, const char *s, int r, int g, int b, int layer)
{
    *(volatile int *)0x004AF598u = 1;                                  /* proportional widths */
    return ((int (__cdecl *)(int, int, int, const char *, int, int, int, int, int, int, int))MENU_TEXT)(
        font, x, y, s, r, g, b, 1, layer, 0x1000, 0x1000);
}

static void Panel(int x, int y, int w, int h, int r, int g, int b)
{
    ((void (__cdecl *)(int, int, int, int, int, int, int))MENU_PANEL)(x, y, w, h, r, g, b);
}

/* A menu line in the game's colours, pulsing when highlighted; darker when it cannot be changed. */
static int Item(int y, const char *s, int selected, int dim)
{
    int v = 0x40;
    if (selected) {
        v = (((int (__cdecl *)(int))MENU_SINE)(Word(MENU_PULSE) << 8) >> 7) + 0x9F;
        v = v < 0 ? -v : v;
    }
    if (dim)
        v = v * 2 / 5;
    return Text(0, 0xA0, y, s, v, v / 2, v / 4, -1);
}

static int Language(void)
{
    int l = Word(LANGUAGE);
    return l >= 0 && l < 6 ? l : 0;
}

static void OptionText(int row, char *out, int size)
{
    int l = Language(), on = -1, value = 0, ok = 1;
    switch (row) {
    case O_FPS:    ok = g_interp_ok; value = g_native; break;
    case O_INTERP:
        ok = g_interp_ok;
        if (ok && (g_native != 60 || g_wanted_fps <= 60))
            on = 0;                                      /* "OFF" */
        else
            value = g_wanted_fps;
        break;
    case O_CAMERA: ok = g_camera_ok; on = g_steadycam; break;
    case O_CARS:   ok = g_cars_ok;   on = g_steadycars; break;
    case O_DEPTH:  ok = g_persp;     on = g_depthbuf; break;
    case O_SORT:   ok = g_persp;     on = g_sort; break;
    case O_FOV:    ok = g_fov_ok;    value = g_fov ? g_fov : FovDefaultOf(FovNatural()); break;
    case O_PAUSE:  ok = g_music_ok;  on = g_pause_music; break;
    default:       snprintf(out, size, "%s", g_label[l][row]); return;
    }
    {   /* the defaults: 60 fps, interpolation to 120, steady camera and cars, depth buffer, sorting on, the screen's
         * view, music paused in the menu */
        int is_default = 0;
        switch (row) {
        case O_FPS:    is_default = value == 60; break;
        case O_INTERP: is_default = on < 0 && value == 120; break;
        case O_FOV:   is_default = !g_fov; break;
        case O_PAUSE: is_default = on == 0; break;
        default:      is_default = on > 0; break;
        }
        const char *d = ok && is_default ? g_default[l] : "";
        if (!ok)
            snprintf(out, size, "%s: -", g_label[l][row]);
        else if (on >= 0)
            snprintf(out, size, "%s: %s%s", g_label[l][row], g_onoff[l][on != 0], d);
        else
            snprintf(out, size, "%s: %d%s", g_label[l][row], value, d);
    }
}

/* FOV-BEGIN */
/* The next multiple of 5 degrees from "fov" (dir 1) or the one before (-1), round from 60 to "max". */
static int FovStep(int fov, int dir, int max)
{
    int v = dir > 0 ? (fov / 5 + 1) * 5 : ((fov + 4) / 5 - 1) * 5;
    return v > max ? 60 : v < 60 ? max : v;
}
/* FOV-END */

/* The option of "row" one step on (dir 1) or back (-1), applied and written to the INI. */
static void Change(int row, int dir)
{
    static const int k_native[3] = {30, 35, 60};
    static const int k_rates[] = {60, 75, 90, 100, 120, 144, 165, 180, 240, 360};   /* 60: off */
    int v, lo;
    switch (row) {
    case O_FPS:                                  /* 30, 35, 60 */
        if (!g_interp_ok) return;
        for (v = 0; v < 2 && k_native[v] < g_native; v++)
            ;
        g_native = k_native[(v + dir + 3) % 3];
        SetRates();
        IniSetInt("NativeFPS", g_native);
        break;
    case O_INTERP:                               /* only with 60 native frames */
        if (!g_interp_ok || g_native != 60) return;
        v = (int)(sizeof k_rates / sizeof *k_rates);
        for (lo = 0; lo < v && k_rates[lo] < g_wanted_fps; lo++)
            ;
        if (dir < 0 || (lo < v && k_rates[lo] == g_wanted_fps))
            lo += dir;                           /* else: a value from the INI, up to the next one of the list */
        g_wanted_fps = k_rates[(lo + v) % v];
        SetRates();
        if (g_wanted_fps > 60)
            IniSetInt("FrameRate", g_wanted_fps);
        else
            IniSet("FrameRate", "off");
        break;
    case O_CAMERA:
        if (!g_camera_ok) return;
        SetSteadyCamera(!g_steadycam);
        IniSet("SteadyCamera", g_steadycam ? "on" : "off");
        break;
    case O_CARS:
        if (!g_cars_ok) return;
        SetSteadyCars(!g_steadycars);
        IniSet("SteadyCars", g_steadycars ? "on" : "off");
        break;
    case O_DEPTH:
        if (!g_persp) return;
        g_depthbuf = !g_depthbuf;
        IniSet("DepthBuffer", g_depthbuf ? "on" : "off");
        break;
    case O_SORT:
        if (!g_persp) return;
        g_sort = !g_sort;
        IniSet("SortByTexture", g_sort ? "on" : "off");
        break;
    case O_PAUSE:
        if (!g_music_ok) return;
        g_pause_music = !g_pause_music;
        IniSet("PauseMusic", g_pause_music ? "on" : "off");
        break;
    case O_FOV:
        if (!g_fov_ok) return;
        v = FovDefaultOf(FovNatural());
        v = FovStep(g_fov ? g_fov : v, dir, g_fov_can_widen ? 170 : v);
        SetFov(v, 0);
        Log("TEMP menu: field of view %d (0 = auto)", g_fov);
        if (g_fov)
            IniSetInt("FieldOfView", g_fov);
        else
            IniSet("FieldOfView", "auto");
        break;
    default:
        return;
    }
    Sound(SOUND_MOVE);
}

static void DrawPage(void)
{
    char text[64];
    int i, w, widest;
    Text(1, 0xA0, 0x54, "BUGGYTWEAKS", 0x7F, 0x7F, 0x7F, 1);
    widest = Text(1, 0xA2, 0x56, "BUGGYTWEAKS", 0x7F, 0x7F, 0x7F, 2);
    for (i = 0; i < O_N; i++) {
        OptionText(i, text, sizeof text);
        w = Item(0x6C + i * 12, text, i == g_row, i == O_INTERP && g_native != 60);
        if (w > widest)
            widest = w;
    }
    widest += 0x20;
    Panel(0xA0 - widest / 2, 0x3B, widest, 0x6C + (O_N - 1) * 12 + 0x10 - 0x3B, 0x3F, 0x7F, 0x7F);
}

/* MENUORDER-BEGIN */
/* The pause menu shows 1..5, 7 (the mod's), 6 (quit), and in a level 8 (the mod's quit to desktop). "before" the
 * highlighted item and "after" what the game's own up or down made of it (it knows 1..6, and may skip item 2): the
 * item it should be. */
static int MenuOrder(int before, int after, int up, int down, int exit)
{
    if (after == before || up == down)
        return after;
    if (down)
        return before == 5 ? 7 : before == 7 ? 6 : before == 6 && exit ? 8 : before == 8 ? 1 : after;
    return before == 1 && exit ? 8 : before == 8 ? 6 : before == 6 ? 7 : before == 7 ? 5 : after;
}
/* MENUORDER-END */

/* FUN_004636E4: 0 in the hub world (game state 2), 1 in a race or level (states 6 and 7), -1 elsewhere (no menu). In
 * the hub the game's own QUIT (string 10) already quits to the desktop; in a level it (string 9) goes back to the
 * hub, and the mod adds item 8 under the hub's wording. Called through a volatile pointer (see g_menu_frame). */
static int (__cdecl *volatile g_menu_place)(void) = (int (__cdecl *)(void))0x004636E4u;
static int InLevel(void) { return g_menu_place() > 0; }

/* The game's frame of its menu, then its up and down put in the shown order. The frame is called through a volatile
 * pointer: GCC 16 took the call through the constant address for undefined behaviour and left the whole branch out
 * (the code ran on past the function's end whenever the menu was closed). */
static void (__cdecl *volatile g_menu_frame)(int) = (void (__cdecl *)(int))MENU_FRAME;

static void GameMenu(int split)
{
    int before = Word(MENU_ITEM), after, up = Pressed(KEY_UP), down = Pressed(KEY_DOWN);
    g_menu_frame(split);
    after = Word(MENU_ITEM);
    if (before && after && !Word(MENU_SLIDER) && !Word(MENU_CONFIRM))
        *(volatile int *)MENU_ITEM = MenuOrder(before, after, up, down, InLevel());
}

static void MusicPoll(void)
{
    if (g_music_ok)
        MusicPause(g_pause_music && Word(MENU_ITEM) && g_frame - g_menu_seen <= 2);
}

/* In place of the two calls of the pause menu's frame. */
static void __cdecl __attribute__((force_align_arg_pointer)) ModMenu(int split)
{
    g_menu_seen = g_frame;
    {                                                                                   /* TEMP */
        static int last_item = -1, last_page = -1, lines;
        if ((Word(MENU_ITEM) != last_item || g_page != last_page) && lines < 200) {
            lines++;
            Log("TEMP menu: frame %u, item %d, page %d, row %d, slider %d, confirm %d, keys up %d down %d enter %d "
                "pause %d, split %d, video mode %#x", g_frame, Word(MENU_ITEM), g_page, g_row, Word(MENU_SLIDER),
                Word(MENU_CONFIRM), Word(KEY_UP), Word(KEY_DOWN), Word(KEY_ENTER), Word(KEY_PAUSE), split,
                Word(VIDEO_MODE));
            last_item = Word(MENU_ITEM);
            last_page = g_page;
        }
    }
    if (Word(MENU_ITEM) == 8 && !InLevel())
        *(volatile int *)MENU_ITEM = 6;          /* no item 8 in the hub world */
    if (Word(MENU_ITEM) == 8 && Pressed(KEY_ENTER) && !Word(MENU_SLIDER) && !Word(MENU_CONFIRM)) {
        Log("Pause menu: exit to desktop");
        QuickExit(0);                /* empties and stops the render thread first */
    }
    if (Word(MENU_ITEM) != 7)
        g_page = 0;                  /* closed by the game */
    else if (!g_page) {
        if (Pressed(KEY_ENTER) && !Word(MENU_SLIDER) && !Word(MENU_CONFIRM)) {
            g_page = 1;
            g_row = 0;
            Sound(SOUND_SELECT);
        }
    } else if (Pressed(KEY_PAUSE) || (g_row == O_BACK && Pressed(KEY_ENTER))) {
        if (Pressed(KEY_PAUSE))
            Sound(SOUND_SELECT);     /* for Enter the game's menu plays it */
        g_page = 0;
    } else {
        if (Pressed(KEY_UP)) {
            g_row = (g_row + O_N - 1) % O_N;
            Sound(SOUND_MOVE);
        }
        if (Pressed(KEY_DOWN)) {
            g_row = (g_row + 1) % O_N;
            Sound(SOUND_MOVE);
        }
        if (Pressed(KEY_LEFT))
            Change(g_row, -1);
        else if (Pressed(KEY_RIGHT) || Pressed(KEY_ENTER))
            Change(g_row, 1);
    }
    if (!g_page) {
        GameMenu(split);
        return;
    }
    ++*(volatile int *)MENU_PULSE;
    if (*(volatile int *)VIDEO_MODE != 0x67) {
        ((void (__cdecl *)(void))SPARKS_MOVE)();
        ((void (__cdecl *)(void))SPARKS_DRAW)();
    }
    DrawPage();
}

/* A network game's onlookers cannot move in the menu: no line for them. */
static int MenuShown(void) { return !(Word(NETWORK) && Word(0x004A27CCu)); }

/* In place of the two calls that draw the game's QUIT line: one line lower, the mod's takes its place. */
static int __cdecl __attribute__((force_align_arg_pointer)) ModQuit(int font, int x, int y, int word, int r, int g,
                                                                    int b, int one, int layer, int sx, int sy)
{
    if (MenuShown())
        y += 12;
    return ((int (__cdecl *)(int, int, int, int, int, int, int, int, int, int, int))MENU_WORD)(
        font, x, y, word, r, g, b, one, layer, sx, sy);
}

/* In place of the pause menu's panel call: the mod's two lines first (where QUIT was, which is now 12 lower, and
 * below QUIT), then the panel two lines taller, and wider if the last line needs it. */
static void __cdecl __attribute__((force_align_arg_pointer)) ModPanel(int x, int y, int w, int h, int r, int g, int b)
{
    x = (short)x;                    /* the game passes 16-bit values */
    y = (short)y;
    w = (short)w;
    h = (short)h;
    if (MenuShown()) {
        Item(h + 0x24, "BUGGYTWEAKS", Word(MENU_ITEM) == 7, 0);
        h += 12;
        if (InLevel()) {                         /* the game's own words for the hub's QUIT (string 10) */
            int v = 0x40, wide;
            if (Word(MENU_ITEM) == 8) {
                v = (((int (__cdecl *)(int))MENU_SINE)(Word(MENU_PULSE) << 8) >> 7) + 0x9F;
                v = v < 0 ? -v : v;
            }
            wide = ((int (__cdecl *)(int, int, int, int, int, int, int, int, int, int, int))MENU_WORD)(
                0, 0xA0, h + 0x24 + 12, 10, v, v / 2, v / 4, 1, -1, 0x1000, 0x1000) + 0x20;
            if (wide > w) {
                x -= (wide - w) / 2;
                w = wide;
            }
            h += 12;
        }
    }
    Panel(x, y, w, h, r, g, b);
}

static int PatchMenu(void)
{
    static const unsigned int frame[2] = {0x40A1B0, 0x40A1C3}, panel[2] = {0x460729, 0x46075B},
                              quit[2] = {0x46067F, 0x4606C7};
    static const unsigned char down[7] = {0x83, 0x3D, 0xDC, 0x23, 0x4A, 0x00, 0x06};
    static const unsigned char up[10] = {0xC7, 0x05, 0xDC, 0x23, 0x4A, 0x00, 0x06, 0x00, 0x00, 0x00};
    int i;
    for (i = 0; i < 2; i++)
        if (!Calls(frame[i], MENU_FRAME) || !Calls(panel[i], MENU_PANEL) || !Calls(quit[i], MENU_WORD))
            return 0;
    if (memcmp((const void *)0x46107E, down, sizeof down) || memcmp((const void *)0x46103D, up, sizeof up))
        return 0;                    /* MenuOrder relies on the game wrapping at 6 */
    for (i = 0; i < 2; i++)          /* the frame's last: without it the line cannot be reached */
        if (!HookCall(quit[i], MENU_WORD, (const void *)ModQuit) ||
            !HookCall(panel[i], MENU_PANEL, (const void *)ModPanel) ||
            !HookCall(frame[i], MENU_FRAME, (const void *)ModMenu))
            return 0;
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *s;
        int wide, limiter, subpixel = 0, camera, cars = 0;
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameA(inst, g_ini, sizeof g_ini);
        s = strrchr(g_ini, '.'); if (s) strcpy(s, ".ini");
        strcpy(g_logpath, g_ini); s = strrchr(g_logpath, '.'); if (s) strcpy(s, ".log");
        DeleteFileA(g_logpath);
        Log("BuggyTweaks %s", VERSION);
        AddVectoredExceptionHandler(1, CrashReport);   /* TEMP */
        QueryPerformanceFrequency(&g_freq);
        timeBeginPeriod(1);
        ReadIni();
        g_profile = (int)GetPrivateProfileIntA("BuggyTweaks", "Profile", 0, g_ini);       /* TEMP */
        if (g_profile == 3) {                                                             /* TEMP */
            g_profile = 1;
            g_sampling = 1;
            g_self_base = (unsigned int)(UINT_PTR)inst;
        }
        g_diag = GetPrivateProfileIntA("BuggyTweaks", "Diagnostics", 0, g_ini) != 0;      /* TEMP */
        g_zskip = Wanted("DepthSkip");
        g_sort = Wanted("SortByTexture");
        RtMode();
        limiter = GetPrivateProfileIntA("BuggyTweaks", "OriginalSpeed", 0, g_ini) ? 0 : PatchLimiter();   /* TEMP test */
        if (!limiter && GetPrivateProfileIntA("BuggyTweaks", "OriginalSpeed", 0, g_ini))
            Log("TEMP test: the game's own frame limiter (original speed)");
        else if (limiter)
            Log("Game speed: %d logic steps per second, one frame per step", g_rate);
        else
            Log("Frame limiter not as expected (another version of bug.exe?): game speed left as it is");
        if (!limiter && g_rt_mode) {                  /* it is set up from the limiter */
            g_rt_mode = 0;
            Log("Render thread: needs the frame limiter patch, not used");
        }
        if (PatchByte(0x487CF6, 0x74, 0xEB) + PatchByte(0x40195F, 0x74, 0xEB) == 2)   /* je -> jmp, twice */
            Log("3dfx renderer: 32-bit desktop accepted");
        else
            Log("3dfx desktop check not as expected: left as it is");
        {   /* TEMP test (INI SubdivDist, percent of the game's distances, 100 = original, 0 = never subdivide) */
            static const unsigned int at[6] = {0x4107D4, 0x4113C7, 0x4123C4, 0x41385E, 0x414451, 0x415335};
            int pct = GetPrivateProfileIntA("BuggyTweaks", "SubdivDist", 100, g_ini), i, ok = 1;
            for (i = 0; i < 6; i++)
                ok &= *(unsigned char *)(UINT_PTR)at[i] == 0x81 && (*(int *)(UINT_PTR)(at[i] + 3) == (i < 3 ? 0x86 : 0x300));
            if (pct != 100 && ok) {
                for (i = 0; i < 6; i++) {
                    DWORD old;
                    int *imm = (int *)(UINT_PTR)(at[i] + 3);
                    VirtualProtect(imm, 4, PAGE_EXECUTE_READWRITE, &old);
                    *imm = pct <= 0 ? -1 : (i < 3 ? 0x86 : 0x300) * pct / 100;
                    VirtualProtect(imm, 4, old, &old);
                }
                Log("TEMP subdivision distances at %d%%", pct);
            }
        }
        wide = Wanted("WideScreen") ? PatchWide() : -2;   /* TEMP test key: off = the 4:3 picture, stretched */
        g_finesub = Wanted("FineSubdivision");
        g_planar = Wanted("PlanarSubdivision");
        switch (wide) {
        case 1:
            if (HookCall(0x40B769, DRAW_OTAG, (const void *)DrawOTag2D) + HookCall(0x47C300, DRAW_OTAG, (const void *)DrawOTag2D) +
                HookCall(0x47E2E9, DRAW_OTAG, (const void *)DrawOTag2D) == 3)
                Log("Wide screen: HUD and menus keep their 4:3 shape (3dfx renderer)");
            else
                Log("Wide screen: 2D list calls not as expected, HUD and menus stay stretched");
            break;
        case -1: Log("Wide screen: 4:3 or narrower picture, 3D left as it is"); break;
        case -2: Log("Wide screen: off (INI), 3D and HUD left as they are"); break;
        default: Log("Wide screen: projection code not as expected, 3D left as it is");
        }
        if (!Wanted("Subpixel"))
            Log("Subpixel precision: off");
        else if (!Renderer3dfx())
            Log("Subpixel precision: needs the 3dfx renderer (config.dat), 3D left as it is");
        else if ((g_znear = GetPrivateProfileIntA("BuggyTweaks", "NearPlane", 80, g_ini)),
                 (g_znear = g_znear < 40 ? 40 : g_znear > 160 ? 160 : g_znear),
                 (subpixel = PatchSubpixel(wide == 1, wide == 1 ? g_k : 1.0f)) != 0)
            Log("Subpixel precision: 3D screen coordinates x%d (H %d for x, %d for y), near points drawn from z %d, "
                "%u patches", SUBPIXEL, g_hx, g_hy, g_znear, g_npatch);
        else
            Log("Subpixel precision: %s not as expected, nothing of it applied", g_bad);
        g_interp_states = (unsigned int)GetPrivateProfileIntA("BuggyTweaks", "InterpStates", 0, g_ini) & 0xFFFFu;
        g_shrink = GetPrivateProfileIntA("BuggyTweaks", "UVShrink", 8, g_ini);
        if (g_shrink < 0 || g_shrink > 16) g_shrink = 8;
        g_wide = wide == 1;
        {
            int fine = Wanted("FineCamera"), persp = Wanted("PerspectiveCorrect");
            int finesub = g_finesub, ends;
            g_finesub = finesub && subpixel;
            ends = subpixel && (fine || g_finesub || (persp && limiter)) && PatchProjectionEnd();
            g_finesub = g_finesub && ends;
            g_persp = ends && persp && limiter;
            if (!persp)
                Log("Perspective correction: off");
            else if (!subpixel || !limiter)
                Log("Perspective correction: needs subpixel precision and the frame limiter patch, textures left affine");
            else if (g_persp)
                Log("Perspective correction: depth recorded at %d projections", PROJ_SITES);
            else
                Log("Perspective correction: %s not as expected, textures left affine", g_bad);
            if (!fine)
                Log("Fine camera: off");
            else if (!subpixel)
                Log("Fine camera: needs subpixel precision, the camera's fraction stays dropped");
            else if (ends && PatchFineCamera())
                Log("Fine camera: the 3D is drawn with the camera's and objects' fractions (9 rotations, %d projections)",
                    PROJ_SITES);
            else
                Log("Fine camera: code not as expected, the camera's fraction stays dropped");
            if (g_persp)
                Log(PatchAddPrim() ? "Own depths: each vertex is looked up among its own polygon's projections"
                                   : "Own depths: the list function not as expected, vertices are found by screen point");
            g_depthbuf = Wanted("DepthBuffer");
            if (!g_depthbuf)
                Log("Depth buffer: off");
            else if (!g_persp) {
                g_depthbuf = 0;
                Log("Depth buffer: needs the perspective correction, painter's order as before");
            } else
                Log("Depth buffer: on for the 3D (Z buffer, coplanar tolerance 1%%%s)",
                    g_zskip ? ", depth drawn only where it can matter" : "");
            g_cells = (g_persp || g_finesub) && PatchCells();
            if (!g_persp)
                Log("Subdivided polygons: need the perspective correction, their texture is left as it is");
            else if (g_cells)
                Log("Subdivided polygons: parent inset %d texel, cells not inset (6 subdividers, 10 cell calls)",
                    g_shrink >= 8);
            else
                Log("Subdivided polygons: code not as expected, cells inset one by one as before");
            g_nearclip = GetPrivateProfileIntA("BuggyTweaks", "NearClip", 32, g_ini);
            g_nearclip = g_nearclip <= 0 ? 0 : g_nearclip < 8 ? 8 : g_nearclip > 160 ? 160 : g_nearclip;
            if (!g_nearclip)
                Log("Near clipping: off");
            else if (!g_persp) {
                g_nearclip = 0;
                Log("Near clipping: needs the perspective correction, near points stay drawn from NearPlane");
            } else
                Log("Near clipping: textured polygons with vertices nearer than NearPlane or clamped are clipped at "
                    "z %d and projected exactly", g_nearclip);
            if (!finesub)
                Log("Fine subdivision: off");
            else if (!subpixel)
                Log("Fine subdivision: needs subpixel precision, grid points and rotations stay in whole units");
            else if (!g_finesub)
                Log("Fine subdivision: projection code not as expected, grid points and rotations stay in whole units");
            else
                Log("Fine subdivision: rotations with their fraction (%d projections), %s, cell clamps -0x400..0x400",
                    PROJ_SITES, !g_cells ? "grid points as the game makes them (subdividers not as expected)" :
                    g_persp ? "exact grid points and cell u, v (inset as whole polygons)" : "exact grid points");
            if (!g_planar)
                Log("Planar subdivision: off");
            else if (!g_finesub || !g_cells)
                Log("Planar subdivision: needs fine subdivision and its subdivider hooks, shapes as the game makes them");
            else
                Log("Planar subdivision: grid points%s and colours on the whole polygon's two triangles",
                    g_persp ? ", u, v" : "");
        }
        if (!Wanted("BothHalves"))
            Log("Both halves: off");
        else if (PatchBothHalves())
            Log("Both halves: whole ground quads are drawn entirely, as the split ones");
        else
            Log("Both halves: ground code not as expected, left as it is");
        g_camlog = GetPrivateProfileIntA("BuggyTweaks", "CamLog2", 0, g_ini) != 0;    /* TEMP diagnostic */
        camera = PatchSteadyCamera();
        g_camera_ok = camera;
        g_steadycam = Wanted("SteadyCamera") && camera;
        if (!Wanted("SteadyCamera"))
            Log("Steady camera: off");
        else if (camera)
            Log("Steady camera: the 3D is drawn from the mean of the last two camera poses (drawing only)");
        else
            Log("Steady camera: frame code not as expected, camera left as it is");
        {
            int steady = Wanted("SteadyCars"), exact = Wanted("ExactCars");
            int hooked = PatchSteadyCars();
            cars = hooked;
            g_cars_ok = hooked;
            g_steadycars = steady && hooked;
            g_exactcars = exact && g_persp && hooked;
            if (!steady)
                Log("Steady cars: off");
            else if (hooked)
                Log("Steady cars: each car is drawn from the mean of its last two poses (4 draw calls, drawing only)");
            else
                Log("Steady cars: car drawing calls not as expected, cars left as they are");
            if (!exact)
                Log("Exact cars: off");
            else if (!g_persp)
                Log("Exact cars: needs the perspective correction, cars stay on whole subpixels");
            else if (hooked)
                Log("Exact cars: textured car polygons are drawn at exact screen positions (drawing only)");
            else
                Log("Exact cars: car drawing calls not as expected, cars stay on whole subpixels");
        }
        g_narrow2d = wide == 1 && Calls(0x40B769, (unsigned int)(UINT_PTR)DrawOTag2D);
        if (!limiter || !subpixel || !camera || !cars || (wide == 1 && !g_narrow2d))
            Log("Frame rate: needs the frame limiter patch, subpixel precision (3dfx renderer) and the camera and "
                "car hooks; one frame per step, NativeFPS and FrameRate not used");
        else if (!PatchInterpolation())
            Log("Frame rate: code not as expected, one frame per step");
        else
            g_interp_ok = 1;
        ReadRates();
        if (g_interp_ok) {
            if (g_fps > g_rate)
                Log("Frame rate: native %d, interpolated to %d frames per second in races over %d logic steps: camera "
                    "and cars in between, the rest of the scene and the HUD as in the step; menus, pause, split screen "
                    "and cuts at %d", g_native, g_fps, g_rate, g_rate);
            else
                Log("Frame rate: native %d over %d logic steps, no interpolation", g_fps, g_rate);
        }
        g_speed_ok = limiter;
        g_fov_ok = subpixel;
        if (g_fov_ok) {
            g_hx_base = g_hx;
            g_hy_base = g_hy;
            g_fov_can_widen = camera && GetPrivateProfileIntA("BuggyTweaks", "TempWiden", 1, g_ini) && PatchFrustum();   /* TEMP test */
            if (!g_fov_can_widen)
                Log("Field of view: camera or culling code not as expected, the view can only be narrowed");
            SetFov(ReadFov(), 1);
        }
        IniChanged();                                /* remember the file as read */
        if (GetPrivateProfileIntA("BuggyTweaks", "TempMenu", 1, g_ini) && PatchMenu())   /* TEMP test */
            Log("Pause menu: BUGGYTWEAKS item added; INI changes are picked up while running");
        else
            Log("Pause menu code not as expected: no BUGGYTWEAKS item");
        if (g_profile)
            Log("TEMP profile: a line per frame over %.1f ms and a summary per second", PROF_SLOW_MS);
        if (g_sampling)
            Log("TEMP sampler: a block per step busy over %.1f ms or without its intermediate frame, totals every 10 s; "
                "BuggyTweaks.asi loaded at %08x", SPIKE_BUSY_MS, g_self_base);
        if (PatchWorker())
            Log("Start-up: worker thread suspended only after its start-up (no hang)");
        else
            Log("Worker thread code not as expected: left as it is");
        g_pause_music = On("PauseMusic");
        switch (PatchMusic()) {
        case 1:  Log("Music: from the files in Music (the CD drive and its volume are the mod's)"); break;
        case 0:  Log("Music: the CD's own audio"); break;
        default: Log("Music: CD audio code not as expected, left as it is");
        }
        if (!g_music_files) {
            if (PatchMixer())
                Log("CD volume: repeated mixer settings left out");
            else
                Log("CD volume call not as expected: left as it is");
        }
        if (!PatchMessageBox())
            Log("MessageBoxA import not as expected: message boxes not logged");
        if (PatchExit())
            Log("Quit: ends the process at once (no hang on exit)");
        else
            Log("ExitProcess import not as expected: quitting left as it is");
    }
    return TRUE;
}
