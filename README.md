# Wrist PPG Heart Rate Estimation

Estimating heart rate from a wrist optical sensor (PPG) during daily activities,
written in C++. Tested on the PPG-DaLiA dataset (15 subjects, ~2.5 hours each).

## Results

### Subject 1 (used for development and tuning)

| Version                          | MAE (bpm) |
|----------------------------------|-----------|
| Band-pass + spectral peak        | 11.1      |
| + tracking (±10 bpm)             | 10.6      |
| + accelerometer motion removal   | 8.8       |

### All 15 subjects (final algorithm)

| Subject | MAE (bpm) | | Subject | MAE (bpm) |
|---------|-----------|-|---------|-----------|
| S1      | 8.8       | | S9      | 24.1      |
| S2      | 12.6      | | S10     | 10.0      |
| S3      | 15.0      | | S11     | 33.2      |
| S4      | 21.2      | | S12     | 12.7      |
| S5      | 44.2      | | S13     | 10.4      |
| S6      | 41.6      | | S14     | 12.1      |
| S7      | 9.4       | | S15     | 12.9      |
| S8      | 13.5      | |         |           |

**Average: 18.8 bpm · Median: 12.9 bpm**

## Step 1: Band-pass filter (0.5–4 Hz)

Removes slow drift and high-frequency noise, keeping only the heart-rate band
(30–240 bpm).

![Filter comparison](filter_comparison.png)

## Step 2: Baseline heart rate estimate

Splits the signal into 8-second windows (2-second steps) and picks the strongest
frequency in each window as the heart rate.

![Baseline results](baseline_hr.png)

**What works:** accurate while sitting still (minutes 0–10) and during large
heart-rate increases.

**What fails:**
- **Random outliers:** single windows where noise wins. A real heart rate
  can't jump 50+ bpm in 2 seconds.
- **Wrong-rhythm clusters:** during repeated movement (e.g. walking), the
  algorithm locks onto the motion rhythm instead of the heartbeat.

## Step 3: Tracking (±10 bpm per window)

After the first window, only searches within 10 bpm of the previous estimate,
since heart rate can't change much in 2 seconds.

![Tracking results](tracking_hr.png)

**What works:** removes most random outliers (e.g. minutes 80–115 now follow
the true heart rate closely).

**What fails:**
- **Drift:** when the tracker loses the heartbeat, it walks away from it
  10 bpm at a time (the vertical streaks).
- **Stuck on motion:** once it locks onto a motion rhythm, the ±10 bpm limit
  keeps it there (e.g. minutes 68–72 and 150–153).

Tracking alone can't tell the heartbeat apart from repeated movement.

## Step 4: Is the error caused by motion?

Ran the same frequency estimator on the accelerometer to find the motion rhythm
in each window.

![Motion vs heart rate](motion_vs_hr.png)

**Confirmed:** during steady movement (e.g. minutes 118–128), the PPG estimate
locks onto the motion rhythm (~100–105 per minute) instead of the heartbeat
(~85–90 bpm). The same happens around minutes 44–46 and 68–72.

**Not every error is motion:** at minutes 150–153 the estimate jumps to
120–145 bpm with no matching motion rhythm, likely tracker drift in a noisy
section.

**Key insight:** when the wrist is still, the accelerometer has no real rhythm
and its estimate is random. So motion should only be removed when there is
strong, consistent movement.

## Step 5: Motion removal

In each window, measures how much the wrist is moving (standard deviation of
the accelerometer). If it's above a threshold, the PPG search skips the motion
rhythm, its double and its half (±5 bpm).

![Motion removal results](motion_removed_hr.png)

**Tuning the motion threshold** (accelerometer standard deviation, in g):

| Threshold | Windows flagged as moving | MAE (bpm) |
|-----------|---------------------------|-----------|
| 0.05      | 2267 of 4603              | 9.87      |
| **0.1**   | **1555 of 4603**          | **8.84**  |
| 0.2       | 1151 of 4603              | 11.04     |
| 0.3       | 815 of 4603               | 12.31     |
| 0.5       | 2 of 4603                 | 10.59     |

- **Too low:** windows where the wrist is still get flagged, and real
  heartbeats are sometimes skipped by mistake.
- **Too high:** real movement isn't flagged, and the tracker gets stuck on the
  motion rhythm.
- Results are very sensitive to this value because tracking is
  path-dependent: one different decision can change the next few minutes.

**What it fixed:**
- Minutes 118–128: the estimate no longer locks onto the ~105/min walking
  rhythm and now follows the true heart rate (~85–95 bpm).
- Minutes 150–153: the jump to 120–145 bpm is gone.

**What still fails:**
- **Heart rate ≈ motion rhythm (minutes 15–20):** when the heart rate rises
  to ~150 bpm during intense activity, the step rhythm is close to the heart
  rate. Skipping the motion rhythm also skips the real heartbeat, so the
  estimate stays at 80–100 bpm.
- **Tracker drift still happens** (e.g. stuck at ~45 bpm around minutes
  66–70, a streak to ~128 bpm near minute 71).

## Step 6: Testing on all 15 subjects

Ran the final algorithm (tuned only on subject 1) on every subject.

- **Average error rose from 8.8 to 18.8 bpm**, as expected when an algorithm
  tuned on one person meets new people.
- **10 of 15 subjects** have errors between 8.8 and 15.0 bpm (median 12.9).
- **5 subjects fail badly** (S4, S5, S6, S9, S11: 21–44 bpm). Errors this
  large suggest the tracker locked onto a wrong rhythm and never recovered,
  rather than brief motion errors.

**Next:** plot the worst subjects (S5, S6) to confirm the cause, then add a way
for the tracker to recover when it gets lost.