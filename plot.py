import numpy as np
import matplotlib.pyplot as plt

ppg = np.loadtxt('S1_ppg.csv')

plt.plot(ppg[:1920])
plt.title('Raw PPG - first 30 seconds')
plt.xlabel('Sample number (64 per second)')
plt.ylabel('PPG value')
plt.show()