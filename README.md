# Wrist PPG Heart Rate Estimation

I wanted to figure out how smartwatches get your heart rate from the light sensor
on your wrist, so I tried building the algorithm myself in C++. I tested it on
PPG-DaLiA, a public dataset where 15 people wore a wrist sensor for about 2.5 hours
each while doing normal stuff (sitting, walking, stairs, cycling, driving), with a
chest ECG recording their true heart rate at the same time.

I built and tuned everything on subject 1 first, then tested on all 15.

## Results

### All 15 subjects

| Subject | Before recovery | With recovery |
|---------|-----------------|---------------|
| S1      | 8.8             | 9.0           |
| S2      | 12.6            | 11.3          |
| S3      | 15.0            | 12.2          |
| S4      | 21.2            | 18.6          |
| S5      | 44.2            | 40.0          |
| S6      | 41.6            | 21.9          |
| S7      | 9.4             | 5.3           |
| S8      | 13.5            | 12.9          |
| S9      | 24.1            | 22.7          |
| S10     | 10.0            | 11.8          |
| S11     | 33.2            | 21.5          |
| S12     | 12.7            | 11.9          |
| S13     | 10.4            | 7.8           |
| S14     | 12.1            | 11.9          |
| S15     | 12.9            | 11.1          |
| **Average** | **18.8**    | **15.3**      |
| **Median**  | **12.9**    | **11.9**      |

All numbers are mean absolute error (MAE) in bpm.

### Subject 1 (what I developed and tuned on)

| Version                          | MAE (bpm) |
|----------------------------------|-----------|
| Band-pass + spectral peak        | 11.1      |
| + tracking (±10 bpm)             | 10.6      |
| + accelerometer motion removal   | 8.8       |
| + tracker recovery               | 9.0       |

## Step 1: Filtering

The raw signal has a lot going on besides your heartbeat. It slowly drifts up and
down, and there's fast jittery noise on top. Heartbeats are somewhere between
30 and 240 bpm (0.5–4 Hz), so I used a band-pass filter to keep just that range.
On this 10-second clip it doesn't look like a huge change, but it centres the
signal around zero and cleans up the small wiggles.

![Filter comparison](filter_comparison.png)

## Step 2: First attempt at estimating heart rate

I cut the signal into 8-second windows (moving forward 2 seconds each time, to
line up with the ECG labels). For each window, I test every heart rate from 30
to 240 bpm and see which one matches the signal best. Basically a hand-written
Fourier transform.

![Baseline results](baseline_hr.png)

It works pretty well when the person is sitting still (first 10 minutes), but it
falls apart in two ways. Sometimes a single window just picks something random
(like 150 bpm when the real value is 70). Other times it picks the wrong value
for a long stretch, which turned out to be motion (more on that below).

## Step 3: Tracking

A real heart rate can't jump 50 bpm in 2 seconds, so after the first window I
only let it search within 10 bpm of the last estimate.

![Tracking results](tracking_hr.png)

This got rid of most of the random dots, but only brought the error down from
11.1 to 10.6. The problem is that once the tracker loses the heartbeat, it either
wanders off 10 bpm at a time (the vertical streaks) or gets stuck on the wrong
rhythm and can't get out (minutes 68–72 and 150–153 are the worst).

## Step 4: Checking if the errors were from motion

I ran the same frequency finder on the accelerometer to see what rhythm the
wrist was moving at. Around minutes 118–128 you can see the estimate sitting
right on top of the motion rhythm (~105/min) instead of the real heart rate
(~85–90). So the algorithm was picking up arm swing from walking, not the
heartbeat.

![Motion vs heart rate](motion_vs_hr.png)

Not every error lined up with motion though. The jump at minutes 150–153 had no
matching motion rhythm, so that one is probably the tracker drifting.

Something I noticed: when the wrist isn't really moving, the accelerometer's
"rhythm" is just random noise. So I can't always remove it, only when there's
real movement.

## Step 5: Removing motion

In each window I check how much the wrist is moving (standard deviation of the
accelerometer). If it's above a threshold, the heart rate search skips the motion
rhythm, plus double and half of it, since those showed up too.

![Motion removal results](motion_removed_hr.png)

Picking the threshold took some trial and error. My first guess (2.0) was way
too high because I didn't know the accelerometer was in units of g, so nothing
got flagged at all. After printing the actual values I tried a range:

| Threshold | Windows flagged as moving | MAE (bpm) |
|-----------|---------------------------|-----------|
| 0.05      | 2267 of 4603              | 9.87      |
| **0.1**   | **1555 of 4603**          | **8.84**  |
| 0.2       | 1151 of 4603              | 11.04     |
| 0.3       | 815 of 4603               | 12.31     |
| 0.5       | 2 of 4603                 | 10.59     |

The weird part was that 0.2 and 0.3 did worse than not removing motion at all.
I think it's because tracking depends on the previous estimate, so one different
decision can send it down a totally different path for the next few minutes.
Too low and it starts skipping real heartbeats, too high and it misses real
movement and gets stuck.

With 0.1, the walking section (minutes 118–128) and the end of the recording
are fixed. It still struggles around minutes 15–20, where the heart rate goes up
to ~150 during intense activity. I think the step rhythm gets close to the heart
rate there, so skipping the motion skips the heartbeat too.

## Step 6: Testing on everyone

This is where it got humbling. Subject 1 was 8.8 bpm, but across all 15 the
average was 18.8.

Most people (10 of 15) were between 9 and 15 bpm. But 5 subjects (S4, S5, S6,
S9, S11) were really bad, 21 to 44 bpm. I plotted the worst one, S5:

![Subject 5](s5_hr.png)

It tracks fine for the first 20 minutes, then loses the heartbeat when the heart
rate goes above ~130 and sits stuck around 30–80 bpm for almost an hour while the
real heart rate is 110–180. Since the tracker can only move 10 bpm per window,
once it falls that far it basically never climbs back.

## Step 7: Letting the tracker recover

To fix the "stuck forever" problem, in every window I also search the full
30–240 range. If the full search and the tracker disagree by more than 20 bpm
for 5 windows in a row (10 seconds), I assume the tracker is lost and jump to
the full-search answer.

This helped a lot. The average went from 18.8 to 15.3 bpm, and 13 of 15 subjects
got better. S6 almost halved (41.6 to 21.9) and S11 went from 33.2 to 21.5, so
their main problem was the tracker getting stuck.

S5 barely changed (44.2 to 40.0). Its heart rate is often close to the walking
rhythm, so the motion removal throws out the real heartbeat, and the full search
skips it too. Recovery can't find something that's being removed. S10 got a bit
worse, so this rule isn't free either.

## What's next

- Figure out how to handle heart rate ≈ motion rhythm (the S5 problem)
- Try different recovery settings, judged on all 15 subjects, not just one
- Eventually build the actual hardware (PPG sensor + Bluetooth board) and run
  this on my own wrist

## How I built this

C++ for the algorithm, Python (numpy, matplotlib) for converting the dataset and
making plots. I used Claude as a tutor while learning the signal processing and
C++; the experiments, tuning and analysis are mine.