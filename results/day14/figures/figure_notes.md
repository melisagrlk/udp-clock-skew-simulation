# Figure captions and interpretation

1. Relative clock offset without artificial jitter (J0, four devices). The slope direction reflects the receiver-minus-sender convention; natural scheduling noise remains.
2. Requested versus actual application-level waiting times (J4, 2,400 packets). Actual waits include scheduling overhead; these are not network latency measurements.
3. Minimum-offset selection for device 1 in J4 (600 raw points, six selected points). Each selected point is the minimum within a 10-second window.
4. Configured versus estimated clock skew for the four devices in J4. Reference values are synthetic configured rates.
5. Mean absolute estimation error for seven preliminary jitter conditions (four devices per condition). Filtering improves some conditions but worsens J0, J2 and J6.
6. MAE versus nominal measurement duration under uniform 0–5 ms jitter. Errors generally decline with duration; one run per duration does not establish an optimum.
7. RMSE versus nominal measurement duration, same experiments as Figure 6.
8. Mean estimated skew and sample standard deviation (not confidence intervals), five repetitions per device under uniform 0–10 ms jitter (R2).
9. Classification accuracy versus acceptance tolerance across 60 repeatability observations per method. The same estimates are reused at each threshold.
10. Classification accuracy at 5 ppm: R0 (disabled), R1 (uniform 0–5 ms), R2 (uniform 0–10 ms), 20 observations per group and method. RAW: 100%, 85%, 65%; FILTERED: 100%, 100%, 80%.
11. RAW confusion matrix at 5 ppm, all 60 repeatability observations. 50 correct, 10 rejected, no incorrect accepted predictions.
12. FILTERED confusion matrix at 5 ppm, same observations. 56 correct, four rejected, no incorrect accepted predictions.

Jitter labels for Figure 5: J0 disabled; J1 constant 5 ms; J2 uniform 0–0.5 ms; J3 uniform 0–2 ms; J4 uniform 0–5 ms; J5 uniform 0–10 ms; J6 clamped normal (mean parameter 5 ms, SD parameter 2 ms, maximum 10 ms).

All figures are based on recorded simulation CSVs, not independent physical devices. Rejection counts do not measure unknown-device detection performance. Figures 3, 4, 5, 6, 9 and 12 are useful candidates for the report; select according to page limit.
