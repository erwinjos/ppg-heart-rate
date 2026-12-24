#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
using namespace std;

const double PI = 3.14159265358979;
const double RESET_DIFF =20; // bpm gap that counts as a big difference
const double RESET_COUNT =5; // big differences in a row before jumping

// Reads a CSV (one number per line) into a vector
vector<double> loadCSV(string filename) {
    vector<double> data;
    ifstream file(filename);

    if (!file) {
        cout << "Couldn't open " << filename << "\n";
        return data;
    }

    double value;
    while (file >> value) {
        data.push_back(value);
    }
    return data;
}

// Reads the accelerometer CSV (x,y,z per line) and returns total movement per sample
vector<double> loadAccMagnitude(string filename) {
    vector<double> mag;
    ifstream file(filename);

    if (!file) {
        cout << "Couldn't open " << filename << "\n";
        return mag;
    }

    string line;
    while (getline(file, line)) {
        replace(line.begin(), line.end(), ',', ' ');   // "x,y,z" -> "x y z"
        stringstream ss(line);
        double x, y, z;
        ss >> x >> y >> z;
        mag.push_back(sqrt(x*x + y*y + z*z));           // length of the 3D vector
    }
    return mag;
}

// Writes a vector to a CSV, one number per line
void saveCSV(string filename, const vector<double>& data) {
    ofstream file(filename);
    for (double v : data) {
        file << v << "\n";
    }
}

// A biquad filter: each output uses the last 2 inputs and last 2 outputs
struct Biquad {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    double process(double x) {
        double y = b0*x + b1*x1 + b2*x2 - a1*y1 - a2*y2;
        x2 = x1;  x1 = x;
        y2 = y1;  y1 = y;
        return y;
    }
};

// Standard Butterworth formulas for the coefficients
Biquad makeLowPass(double cutoff, double fs) {
    double w = 2 * PI * cutoff / fs;
    double alpha = sin(w) / (2 * 0.7071);
    double a0 = 1 + alpha;

    Biquad f;
    f.b0 = (1 - cos(w)) / 2 / a0;
    f.b1 = (1 - cos(w)) / a0;
    f.b2 = (1 - cos(w)) / 2 / a0;
    f.a1 = -2 * cos(w) / a0;
    f.a2 = (1 - alpha) / a0;
    return f;
}

Biquad makeHighPass(double cutoff, double fs) {
    double w = 2 * PI * cutoff / fs;
    double alpha = sin(w) / (2 * 0.7071);
    double a0 = 1 + alpha;

    Biquad f;
    f.b0 = (1 + cos(w)) / 2 / a0;
    f.b1 = -(1 + cos(w)) / a0;
    f.b2 = (1 + cos(w)) / 2 / a0;
    f.a1 = -2 * cos(w) / a0;
    f.a2 = (1 - alpha) / a0;
    return f;
}

// Band-pass a whole signal: high-pass then low-pass
vector<double> bandPass(const vector<double>& signal, double fs) {
    Biquad highPass = makeHighPass(0.5, fs);
    Biquad lowPass  = makeLowPass(4.0, fs);

    vector<double> out;
    for (double sample : signal) {
        out.push_back(lowPass.process(highPass.process(sample)));
    }
    return out;
}

// How much a window of the signal varies (standard deviation)
double windowStd(const vector<double>& signal, int start, int length) {
    double mean = 0;
    for (int n = 0; n < length; n++) mean += signal[start + n];
    mean /= length;

    double var = 0;
    for (int n = 0; n < length; n++) {
        double d = signal[start + n] - mean;
        var += d * d;
    }
    return sqrt(var / length);
}

// Finds the strongest rhythm between minBpm and maxBpm in one window,
// ignoring any bpm within skipWidth of the values in skip.
// Returns -1 if every candidate was skipped.
double estimateHR(const vector<double>& signal, int start, int length, double fs,
                  double minBpm, double maxBpm,
                  const vector<double>& skip = {}, double skipWidth = 0) {
    double bestBpm = -1;
    double bestPower = -1;

    for (double bpm = minBpm; bpm <= maxBpm; bpm += 1) {
        bool skipThis = false;
        for (double sk : skip) {
            if (fabs(bpm - sk) <= skipWidth) skipThis = true;
        }
        if (skipThis) continue;

        double freq = bpm / 60.0;
        double re = 0, im = 0;
        for (int n = 0; n < length; n++) {
            double angle = 2 * PI * freq * n / fs;
            re += signal[start + n] * cos(angle);
            im -= signal[start + n] * sin(angle);
        }
        double power = re*re + im*im;

        if (power > bestPower) {
            bestPower = power;
            bestBpm = bpm;
        }
    }
    return bestBpm;
}

int main() {
    const double PPG_RATE = 64.0;          // PPG samples per second
    const double ACC_RATE = 32.0;          // accelerometer samples per second
    const double MAX_JUMP = 10;            // max HR change between windows (bpm)
    const double MOTION_THRESHOLD = 0.1;   // accelerometer variation that counts as "moving"
    const double SKIP_WIDTH = 5;           // skip PPG candidates within this many bpm of motion

    // Windows: 8 seconds long, moving 2 seconds each time
    const int PPG_WINDOW = 8 * 64, PPG_STEP = 2 * 64;
    const int ACC_WINDOW = 8 * 32, ACC_STEP = 2 * 32;

    double sumOfMAEs = 0;   // lives outside the loop, so it keeps adding up across subjects

    for (int s = 1; s <= 15; s++) {
        vector<double> ppg = loadCSV("S" + to_string(s) + "_ppg.csv");
        vector<double> hr  = loadCSV("S" + to_string(s) + "_hr.csv");
        vector<double> acc = loadAccMagnitude("S" + to_string(s) + "_acc.csv");

        vector<double> ppgFiltered = bandPass(ppg, PPG_RATE);
        vector<double> accFiltered = bandPass(acc, ACC_RATE);

        vector<double> estimates;
        double totalError = 0;
        double prev = -1;
        int disagree_count = 0; // starts at 0 for each subject

        for (int i = 0; i < (int)hr.size(); i++) {
            int ppgStart = i * PPG_STEP;
            int accStart = i * ACC_STEP;
            if (ppgStart + PPG_WINDOW > (int)ppgFiltered.size()) break;
            if (accStart + ACC_WINDOW > (int)accFiltered.size()) break;

            // 1. Motion: its rhythm and how strong it is
            double mot = estimateHR(accFiltered, accStart, ACC_WINDOW, ACC_RATE, 30, 240);
            double strength = windowStd(accFiltered, accStart, ACC_WINDOW);

            // 2. If really moving, skip the motion rhythm, its double and its half
            vector<double> skip;
            if (strength > MOTION_THRESHOLD) {
                skip = {mot, mot * 2, mot / 2};
            }

            // 3. Heart rate search (with tracking)
            double lo = 30, hi = 240;
            if (prev > 0) {
                lo = max(30.0,  prev - MAX_JUMP);
                hi = min(240.0, prev + MAX_JUMP);
            }
            double est = estimateHR(ppgFiltered, ppgStart, PPG_WINDOW, PPG_RATE, lo, hi, skip, SKIP_WIDTH);

            // If everything in range was skipped, keep the previous estimate
            if (est < 0) {
                est = (prev > 0) ? prev : estimateHR(ppgFiltered, ppgStart, PPG_WINDOW, PPG_RATE, 30, 240);
            }

            double fullEst = estimateHR(ppgFiltered, ppgStart, PPG_WINDOW, PPG_RATE, 30, 240, skip, SKIP_WIDTH);
            if (fabs(fullEst-est) > RESET_DIFF){
                disagree_count++;
            } 

            else {
                disagree_count = 0;
            }

            if (disagree_count >= RESET_COUNT){
                est = fullEst;
                disagree_count = 0;
            }

            estimates.push_back(est);
            totalError += fabs(est - hr[i]);
            prev = est;
        }

        double mae = totalError / estimates.size();
        cout << "S" << s << "  MAE: " << mae << " bpm\n";
        sumOfMAEs += mae;

        saveCSV("S" + to_string(s) + "_estimates.csv", estimates);
    }

    cout << "Average MAE across 15 subjects: " << sumOfMAEs / 15 << " bpm\n";
    return 0;
}