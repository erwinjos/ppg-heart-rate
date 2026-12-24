import pickle, numpy as np



for i in range(1,16):
    with open(f'data/PPG_FieldStudy/S{i}/S{i}.pkl', 'rb') as f:
        d = pickle.load(f, encoding='latin1')
        
    np.savetxt(f'S{i}_ppg.csv', d['signal']['wrist']['BVP'], delimiter=',')   # 64 Hz
    np.savetxt(f'S{i}_acc.csv', d['signal']['wrist']['ACC'], delimiter=',')   # 32 Hz, x/y/z
    np.savetxt(f'S{i}_hr.csv', d['label'], delimiter=',')                     # true HR, one per 2 s
    print(f'S{i} done')
