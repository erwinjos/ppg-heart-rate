import numpy as np
import matplotlib.pyplot as plt

hr = np.loadtxt('S1_hr.csv')
est = np.loadtxt('S1_estimates.csv')
motion = np.loadtxt('S1_motion.csv')
n = len(est)
t = np.arange(n) * 2 / 60

plt.style.use('dark_background')
fig, ax = plt.subplots(figsize=(12, 5), layout='constrained')
fig.patch.set_facecolor('#0d1117')
ax.set_facecolor('#0d1117')

ax.scatter(t, motion, color='#4cc9f0', s=4, alpha=0.4, label='Motion rhythm (accelerometer)')
ax.plot(t, hr[:n], color='white', linewidth=1.5, label='True HR (ECG)')
ax.scatter(t, est, color='#ff4d6d', s=4, alpha=0.6, label='My estimate (PPG)')

ax.set_title('Subject 1  ·  is the error caused by motion?', loc='left', fontsize=14, fontweight='bold')
ax.set_xlabel('Time (minutes)')
ax.set_ylabel('Rhythm (per minute)')
ax.set_ylim(30, 180)
ax.grid(alpha=0.15)
ax.spines[['top', 'right']].set_visible(False)
ax.legend(frameon=False, loc='upper right')

plt.savefig('motion_vs_hr.png', dpi=200, facecolor=fig.get_facecolor())
plt.show()