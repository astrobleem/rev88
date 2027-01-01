REV/88                         DOS ENGINE BENCH
------------------------------------------------------------

Keep all four EXEs together. At a DOS color text prompt,
type REV88 to pick your video and sound before starting.
First run selects color text and PC speaker.

HARDWARE SETUP
--------------
Tab or Left/Right   Switch video and sound columns.
Up/Down or W/S      Select a mode or sound output.
U                   Choose MPH or KM/H at startup.
P                   Cycle Tandy mixes, including Twin PSG.
O                   Add the native mix to a selected card.
I                   Choose the Mindscape or CMS base port.
T                   Silent video test. Press a key or wait
                    about six seconds to return to setup.
Enter               Save your choices and start the bench.
R                   Run once without changing the file.
Esc                 Quit setup without saving.

REV88 remembers your choices in REV88.CFG in the current
DOS directory. It always shows the menu before switching
modes. If the screen goes black during a test, wait for
the menu to return and choose color text. The video card
check cannot tell which modes your monitor accepts.

Choose Tandy only on compatible hardware. Press Y to
confirm. Twin PSG requires the second chip at 2C0h.
Sound Blaster uses your DOS BLASTER settings, shown in
the menu. A plus sign means both outputs play together.
Press Y only after checking the displayed card addresses.
Version 1 settings still load. Saving changed settings
writes version 2, including the layer and both PSG ports.

If the disk is full or write protected, use R. After a
disk error, back up REV88.CFG, REV88.TMP and REV88.OLD
before moving them aside. The .OLD file holds the last
configuration during replacement. Your .ENG builds are
separate. Changing settings on the bench leaves the
startup choices alone.

DIRECT START
------------
These commands skip the menu and ignore REV88.CFG.
Each dashboard can also run on its own.

REV       Tandy 1000 mode 9, PSG at C0h and PC speaker.
REVGA     Color PC graphics with PC speaker. Auto-selects
          CGA, EGA or VGA. VGA now defaults to 640x480.
REVPC     Color PC 80x25 text with PC speaker.

Use plain DOS. Start with the volume low and exit with Esc.
The program takes over the keyboard and timer while running.
Add /DEMO to any dashboard for a short automatic pull.

VGA MONITOR CHECK
-----------------
REVGA /VGA60 /TEST   Briefly show 640x480 at about 60 Hz.
                     Press a key or wait for DOS to return.
REVGA /VGA60         Run the bench in the same mode.
REVGA /VGA           Original fast 320x200 at about 70 Hz.

Use a timing supported by your monitor. /TEST is silent
and ends automatically even if the picture stays black.
REVGA detects the video card only. /CGA and /EGA can still
output 70 Hz on VGA hardware. If normal DOS text works,
REVPC keeps the controls, sound options and garage in text.
Use REV only on compatible Tandy hardware.

SOUND OPTIONS
-------------
REV /TWIN       Tandy with an enabled second PSG at 2C0h.
                Only use this with compatible hardware.
REVGA /SB       Sound Blaster FM engine and digital effects.
REVPC /SB386    386+ and SB 2.0+ with a digital engine.
REVGA /VGA60 /SB386   Same sound in VGA at 60 Hz.
REVPC /FM       AdLib-compatible FM only.
REV /TWIN /SB   Sound Blaster plus both PSGs and speaker.
REV /MMB        Mindscape Music Board at 300h.
REV /MMB /TWIN  Mindscape + both Tandy PSGs + PC speaker.
REVGA /CMS      CMS / Game Blaster at 220h, stereo.
REVPC /GUS      Gravis UltraSound via ULTRASND, stereo.

Choose one card per launch. All three dashboards accept
/TEST, /MUTE to start muted, and /LAYER with any card.
For example, REV /MMB:310 /LAYER adds the native Tandy
mix with a Mindscape at 310h. O cycles outputs in the app.
On REV, /PSG leaves out the speaker and /SPEAKER selects
the speaker alone for the native mix. For Sound Blaster
effects use the BLASTER variable for your actual card.
For example, a card at 220h on IRQ 7 and DMA 1 could use

    SET BLASTER=A220 I7 D1 T6

Supported bases are 210h to 280h in steps of 10h. Use IRQ
5 or 7 and 8-bit DMA 1 or 3. Never share these with other
devices. Check for hard disk and printer conflicts on XT
machines. If unsure, use /FM to avoid DSP, IRQ and DMA setup.

With /SB you hear the starter, shift clunk, exhaust pops
and turbo vent through the 8-bit DSP. Missing or unsupported
settings or a failed DSP check leave FM at 388h. If no FM
chip is found the program uses the normal sound for your PC.

SOUND BLASTER 386 PCM
---------------------
Choose Sound Blaster 386 PCM in REV88 or launch with
/SB386. Use a 386 or later, OPL and a Sound Blaster
2.0, Pro or 16 with the BLASTER settings above. This
plays a continuous 12500 Hz 8-bit mono engine. Each
cylinder fires into a resonant exhaust. Shifts, pops
and the turbo valve can sound together.

Try F4 then 4 for the Blown Big Block. Tap W to rev.
Press T, F7 and F to launch. Slow down with S. Try F4
then 2 for the Turbo Six. O cycles sound and M mutes.

An older CPU or DSP falls back to /SB. Missing settings
or a failed DSP leave FM active. Without OPL you get
native sound. Try REVPC /SB386 /DEMO. Look for zero
underruns, late 0 and restored 1. Use /SB if the audio
breaks up. Tested in emulation. ISA hardware unverified.

MINDSCAPE, CMS AND GRAVIS
-------------------------
Use /MMB and /CMS only with matching hardware already set
up. These are direct writes. There is no detection. Never
use a port occupied by another device such as an XT disk
controller, Ethernet adapter or a different sound card.

/MMB:300   Dual AY-3-8910. Also 220, 2F0, 310 or 320.
/CMS:220   Dual SAA1099. Also 210, 230, 240 or 250.

On PicoMEM enable the device first with the matching
firmware and PMINIT. REV/88 does not change PicoMEM setup.
For Twin PSG, also enable the extra Tandy chip at 2C0h.
The GUS emulation requires PicoMEM 2 or another GF1 device.

/GUS uses a dedicated, initialized GF1. It resets the chip
and overwrites the bottom 12 KiB of card RAM. Exit other
sound software first. Use the ULTRASND value for your
actual card, for example SET ULTRASND=240,3,3,5,5.
Check both I/O ranges (240h AND 340h in this example).
A GUS at 220h also uses 320h, often an XT disk controller.
The driver uses programmed I/O without audio DMA or IRQ.
Missing settings or a failed RAM check select native sound.

HEAR THE DIFFERENCE
-------------------
F4, 4 loads the Blown Big Block. Use Tab to find SOUND.
Compare the idle with 1/2 for firing and 3/4 for exhaust.
Blip W and try 9/0 to vary the blower whine.

F4, 2 loads the Turbo Six. Let boost rise, then lift off W
or shift up with E. On SOUND use 7/8 for off, hiss or
flutter. On a Sound Blaster listen for the gear clunk
followed by the valve venting on a shift under boost.

TRY THIS
--------
1. It starts in neutral. Blip W or tap F for full throttle.
2. Let it hit the limiter. Try Z and X to change the rhythm.
   L swaps the hard cut for a smooth RPM hold.
3. Tap I for turbo, then again for a belt-driven blower.
   Raise boost with =. Watch the power and torque peaks.
4. Hit E to load the engine in first. Tap E again near
   redline. Q shifts down. U swaps MPH and KM/H.
5. Hit S to cancel the throttle latch and slow the roller.
   N returns to neutral. Tab cycles ENGINE, SOUND and CAR.

TRY A TIMED RUN
---------------
1. Press F4 then 3 for the Twin Cam Four. Press V for CAR.
2. T stages at idle in first gear. Tap F for full throttle.
   The clock starts with movement and freezes at 60 MPH.
   At 1400 kg the Twin Cam takes 9.43 s in first gear.
3. Press T again. Your last result moves to LAST. Press 1
   four times to take the car from 1400 kg to 1000 kg.
   Tap F and compare. Expect 6.68 s. Key 2 adds weight.
4. Use F2 to save both BEST times and trap speed. Saving is
   manual. Use F3 to bring the tune and its record back.

TRY A QUARTER MILE
------------------
Start fresh with F4, 3. On CAR, press 6 five times for 6AUTO
and G for TC ON. Keep 1400 kg and a 4.08 final drive.
Press T, then F. At 86 x 86 mm the Twin Cam takes 7.70 s to
60 MPH and runs the quarter in 15.90 s at 100 MPH.

Press T. Tap 8 four times and 0 six times. This gives you
90 x 92 mm, 2341 cc or 2.34 L. Press F again. Look for
7.03 s to 60 MPH and 15.32 s at 102 MPH for the quarter.

Both clocks count road motion on every page, including F7.
The graphics footer shows 0-60 until the quarter is done.
CAR keeps both visible. The finish lines stay at 60 MPH and
1320 feet even with KM/H selected. Times use 60 Hz ticks
rounded to hundredths. A slow tune can finish the quarter
before hitting 60. DYNO keeps roller 0-60 only.

TRAP is average speed through the last 66 feet of the last
completed quarter. PB shows that speed for your quickest
quarter. U switches speed units. Stage with T to move both
finishes to LAST, rearm and clear the throttle latch. A full
stop also rearms the clocks. ERR or RETRY means stage again.
Each clock tops out at 99.98 s.

Changing weight, gearing, TC or engine performance clears
both bests and voids a moving attempt. LAST keeps your
previous finishes. Sound, units and F7 leave timing alone.

WHEELSPIN AND TRACTION CONTROL
------------------------------
V       Switch between CAR and ENGINE. CAR shows road and
        tire speed. TIRE exceeds ROAD when the tire slips.
1 / 2   On CAR, remove / add 100 kg. Range 500-3000 kg.
        One step below 500 selects the unloaded DYNO roller.
3 / 4   On CAR, lower / raise final-drive ratio by 0.04.
        Range 2.48-5.52. Factory gearing is 4.08.
5 / 6   On CAR, choose stock six-speed, muscle wide four,
        rally close five, sport close six, touring six,
        six-speed automatic or continuously variable drive.
        The edit selects neutral and resets the timed run.
        In 6AUTO, shift up from neutral, then just rev.
        It shifts early on lift, downshifts under load and
        brakes back to first. T stages it in drive.
        CVT continuously adjusts reduction, without stepped
        shifts. E selects drive and T stages in drive.
7 / 8   On CAR, reduce / increase bore by 1 mm (60-120).
9 / 0   On CAR, reduce / increase stroke by 1 mm (50-120).
        Read total cc, liters and cc per cylinder. Pushrod
        starts at 105 x 95 mm, the other piston families at
        86 x 86 mm. Twin Rotor has two fixed 654 cc rotors.
        More displacement adds torque with diminishing gains.
        Longer stroke brings the peak down the rev range.
        The torque knob rates the stock-size engine.
G       Toggle traction control from anywhere on the bench.
        Factory builds start with TC off. TC limits torque
        to keep the tires gripping.
The tiny oval beside the tachometer follows actual road distance.
Burnouts and unloaded dyno runs leave its car in place. T resets it.

F7      Toggle the low rear three-quarter cutaway. Watch
        the tire mark, suspension and exhaust. The graphics
        dashboards use pre-rendered frames. REVPC animates
        the same action in text. F7 returns to the bench.

Load the Blown Big Block with F4 then 4. Press T to stage.
At rest, hold S and add W. The front brakes hold the car
still while the tire spins. Release S and keep holding W to
launch. Only road motion starts the clock. Use W for this
test because S cancels the F throttle latch.

Press G to turn TC on and repeat. Then try the Sunday Single.
A weak engine may keep its grip even with TC off.

A little vapor leaves the pipe at idle. The limiter and
exhaust pops can light it up even in neutral. Under load,
the rear settles. Sustained wheelspin above about 8 MPH of
slip makes smoke at the contact patch. It clears as you
regain grip. Wheel animation slows for visibility at speed.
Use the TIRE reading on CAR to measure it.

The pavement follows road distance. Twice the speed moves
it twice as far in the same time, even on a slow display.
It stays put at zero MPH. Press S at speed.
The stop lamp brightens and the rear rises, then settles.

LIFT means the tires are unloading. The suspension extends
while the tires still touch the road. During AIR the wheels
leave the ground. Watch for the gap under the tread and the
bounce on landing. A heavier car can stay planted throughout.

To try a 283 MPH takeoff, use a 1200 kg car with a 12-cylinder
pushrod engine, 700 Nm, 8500 RPM, supercharger at 20 PSI,
4.76 final drive, AUTO and TC on. Press T, F7 and F. Give
it about a minute. Air time can be less than a second.

For a clean dyno pull, go to CAR with V and tap 1 until
DYNO appears. Press T, F7 and hold W. The tire turns the
drum. The speed is the roller equivalent. You can see the
exhaust and the drum without a cloud of tire smoke.
Return with F7 and press 2 on CAR to add vehicle weight.

YOUR GARAGE
-----------
F4      Factory builds. Space switches pages, 1-8 selects.
H       Engine layout: legacy, inline, cross-plane V8, even-V,
        boxer, 45-degree V-twin or twin rotary.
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
with the throttle off. The engine, weight, final drive,
TC setting, bore, stroke, both best times and the matching
trap speed, boost, limiter, pops and P mix return.
Units, card output, mute and /TWIN stay local. Factory builds
keep your P mix and start at 1400 kg, 4.08, with no record.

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

Press Space in FACTORY BUILDS for the second page:
1  Straight Six     Equal inline firing
2  Flat-plane V8    Even bank pulses, brighter collector
3  Boxer Six        Opposed-bank envelope
4  45 Deg V-twin    Unequal 315/405-degree firing intervals
5  Twin Rotor       Two rotors, two firings per shaft turn
6  Even V10         Even-bank high-rev preset
7  Rally Boxer      Turbo flat-four with flutter
8  Crossplane V8    Uneven 270/180/90/180-degree bank gaps

H cycles the engine layout on the dashboard. In explicit
layouts the cylinder control respects the arrangement:
cross-plane V8 has 8 cylinders; V-twin and twin rotor have
2 cylinders or rotors; even-V and boxer take even counts.
Legacy layout keeps all previous behavior. The chip sound
models the pitch and envelope, not a measured acoustic
recording, and retains the 8500 RPM maximum.

The garage shows induction, weight in kg, estimated peak HP
and NM, and both best times. ON BENCH shows your current
tune. All eight save slots are yours.

SAVE FILES
----------
Run from a writable DOS directory. All versions share the
files REV88-1.ENG through REV88-8.ENG on the current drive
in the current directory. To share a build, copy its file to
a free slot on the other disk. Change the digit in the
filename if needed. The PC versions preserve
Tandy mix settings.

Version 1-3 builds still load at factory 4.08 gearing. Older
vehicle times appear as LAST when recalled. Set a new BEST
on street tires. The DYNO roller keeps its old BEST. A tune
with nondefault final drive or engine configuration uses a
46-byte version 4 record. Stock legacy tunes retain older
canonical records. Nonstock gearboxes use a 47-byte version
5 record. Versions 1-5 load with stock bore and stroke.
Custom dimensions or a quarter record use 53-byte version 6.
Older programs cannot load v6. Save in a new slot if you
still play an older version.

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
U       Toggle MPH and KM/H. Add /KMH to start in metric.
O       With a card, cycle card alone / layered / native.
        /TWIN with a card starts layered. P sets the Tandy
        part of the mix. M silences every output.
P       Tandy mix. PSG + speaker / PSG only / speaker only.
        With /TWIN the two PSGs operate as a pair.
M       Mute or unmute all sound
Esc     Silence the outputs and return to DOS

READING THE DYNO
----------------
Cyan is horsepower. Torque in Nm is yellow, magenta on CGA.
The white line follows RPM. The curves show estimated full
throttle with boost settled. Both share a vertical scale
that fits the larger peak. Compare the peak numbers between
tunes. The graph spans 0-8500 rpm and stops at your redline.

LIVE follows throttle, boost, shift cuts and the limiter.
Zero on a hard cut is intentional. The PC text version shows
live and peak values without the graph. These are toy engine
estimates. They are not measurements or real tuning advice.

The original gearbox has six forward ratios and automatic
clutch slip. CAR 5/6 selects other manual gearboxes, a
six-speed automatic, or a CVT. Press E from neutral to engage
drive, or T to stage first. Automatic/CVT do not require
manual shifts. A manual downshift that would over-rev the
engine is rejected.
HOLD lights when the throttle is latched. In graphics mode
the bar above HOLD shows throttle. The right bar shows boost.

HOW FAST?
---------
The speedometer follows road speed. The model assumes a
2-meter tire circumference and adjustable final drive.
Neutral blips at rest read zero. Shorter gearing means
higher engine RPM and axle force at a given road speed;
changing gearing never teleports the car or alters elapsed
clock units. Speed carries through shifts and coasting.
Press S to slow down.

Vehicle weight, tire grip, throttle, torque, boost, gear
ratio and final drive determine acceleration. Vehicle mode adds rolling
resistance and air drag. DYNO uses an unloaded roller.
Cylinders change the sound and move the torque peak. A light
flywheel helps the engine rev freely. These simulated times
are for comparing tunes.

Default engines are a pushrod eight, turbo inline six and
twin-cam four. The base name stays put when you change
cylinder count or induction. Save edits before resetting,
loading another build, changing base or quitting.

Inspired by https://keir.is/revving
Built with https://github.com/astrobleem/libtandy
See LIBTANDY.TXT for the library license.
