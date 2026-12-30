REV/88                         DOS ENGINE BENCH
------------------------------------------------------------

Run REV on a Tandy 1000 with 320x200 mode 9 and the stock PSG
at C0h. It also plays the PC speaker. On a plain color PC,
run REVPC instead for 80x25 text and the speaker.

Optional  REV /TWIN
          Only for a Tandy with a second compatible PSG enabled
          on PicoMEM at 2C0h. No hardware detection.

Both EXEs stand alone. Copy the one you need. Use plain DOS,
start with a low volume if adjustable, and exit with Esc.
The program takes over the keyboard and timer while running.
Run REV /DEMO or REVPC /DEMO for a short automatic pull.

TRY THIS
--------
1. It starts in neutral. Blip W or tap F for full throttle.
2. Let it hit the limiter. Try Z and X to change the rhythm.
   L swaps the hard cut for a smooth RPM hold.
3. Tap I for turbo, then again for a belt-driven blower.
   Raise boost with =. Watch the power and torque peaks.
4. Hit E to load the engine in first. Tap E again near
   redline and watch where the needle lands. Q shifts down.
5. Hit S to cancel the throttle latch and slow the roller.
   N returns to neutral. Tab changes the five tuning controls.

YOUR GARAGE
-----------
F4      Factory builds. Pick 1-8 from the list below.
F2      Save. Pick a slot from 1-8, type a name and hit Enter.
F3      My builds. Press 1-8 to start a saved engine.
Tab     Switch between the two lists while loading.
Esc     Cancel and go back to the bench.

Try F4 then 4. Hold W until the blower hits the hard cut.
Change the boost and cut length. Press F2, 1, give it a name
and press Enter. Now you can try another motor and use F3, 1
to get yours back, even after a reboot.

Use up to 16 letters, numbers, spaces, hyphens, plus signs
or periods. Names are uppercase. On an occupied slot, type a
new name, Backspace to edit or Enter to keep the old name.
Press Y to confirm replacement. N or Esc cancels.

The bench pauses in these menus. Loading starts in neutral
with the throttle off. Both tuning pages, base engine, boost,
limiter, pops and Tandy P mix come back. Mute and /TWIN stay
local. Factory builds keep your current P mix as well.

FACTORY BUILDS
--------------
1  Pushrod Eight     Cross-plane idle and a hard cut at 6200
2  Turbo Six         Smooth six with 12 psi and flutter
3  Twin Cam Four     Light flywheel, 8500 rpm
4  Blown Big Block   10 psi blower and a long limiter cut
5  Rally Five        Uneven firing and 16 psi. Lift to vent.
6  Sunday Single     Slow flywheel and a 600 rpm idle
7  Grand Tourer V12  Even firing, soft limiter, no pops
8  Boosted Triple    Quick spool, 18 psi and a short cut

The HP and NM columns show estimated peaks. RPM is the
limiter setting. ON BENCH shows your current tune. Factory
builds are built in. All eight save slots are yours.

SAVE FILES
----------
Run from a writable DOS directory. REV and REVPC share the
same 41-byte files, REV88-1.ENG through REV88-8.ENG, on the
current drive in the current directory. To share a build,
copy its file to a free slot on the other disk. Change the
digit in the filename if needed. REVPC uses the PC speaker
but preserves Tandy sound settings.

Allow one free cluster for a temporary file when saving.
Bad files are marked invalid and cannot be overwritten in
the menu. After a disk error, keep copies of any .TMP, .BAK
and .ENG files before moving them out of the way. A .BAK
holds the previous tune. Try a copy under a free .ENG name.

TUNING
------
The keys on the left decrease a value. Those on the right
increase it. Hold either key to repeat. Edits are live.

Keys    ENGINE                   SOUND (press Tab)
1 / 2   Cylinders 1-12           Even / uneven / cross
3 / 4   Base torque 100-700 Nm   Exhaust 0-5
5 / 6   Idle 600-1600 rpm        Turbo lag 0-5
7 / 8   Redline 4000-8500 rpm    Blow-off off / hiss / flutter
9 / 0   Flywheel 4-24 kg         Compressor whine 0-5

I       Natural / turbo / supercharger
- / =   Boost target 0-20 psi. Display shows actual / target.
        Natural aspiration keeps the target but makes no boost.
L       Hard cut / soft hold at the selected redline
Z / X   Cut duration 33-150 ms. Only affects hard cut.
B       Exhaust pops on lift, shifts and hard cuts
C       Cycle the three base engines and restart in neutral.
R       Reset to base defaults. F3 recalls your saved tune.
Enter   Stop or restart the engine, keeping your tune.

W / S   Throttle / brake. Up and down arrows also work.
F       Latch or release full throttle. Brake cancels it.
Q / E   Shift down / up. Left and right arrows also work.
Space   Hold to disengage the clutch and free-rev in gear.
N       Neutral
P       Tandy mix. PSG + speaker / PSG only / speaker only.
        With /TWIN the two PSGs operate as a pair.
M       Mute or unmute all sound
Esc     Silence the outputs and return to DOS

READING THE DYNO
----------------
On the Tandy, cyan is horsepower and yellow is torque in Nm.
The white line follows RPM. The curves show estimated full
throttle with boost settled. Both share a vertical scale
that fits the larger peak. Compare the peak numbers between
tunes. The graph spans 0-8500 rpm and stops at your redline.

LIVE follows throttle, boost, shift cuts and the limiter.
Zero on a hard cut is intentional. The PC text version shows
live and peak values without the graph. These are toy engine
estimates. They are not measurements or real tuning advice.

The gearbox has six forward ratios and automatic clutch slip.
A downshift that would over-rev the engine is rejected.
Green HOLD on the Tandy means the throttle is latched.
The bar above it shows throttle. The right bar shows boost.

Default engines are a pushrod eight, turbo inline six and
twin-cam four. The base name stays put when you change
cylinder count or induction. Save edits before resetting,
loading another build, changing base or quitting.

Inspired by https://keir.is/revving
Built with https://github.com/astrobleem/libtandy
See LIBTANDY.TXT for the library license.
