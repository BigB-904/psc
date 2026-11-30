# Policy comparison — i5-7500 (4C/4T), WSL2, src 2ea5ee0

Interleaved protocol: 4 rounds x 3 timed runs per policy, median seconds.

```
graph                 P    fixed512  fixed_best     authors    parallel      growth   (median s; growth/512)
CHEM_5                1       6.235       5.266       6.589       6.359       5.509   0.88
CHEM_5                4       2.441       2.225       2.629       2.676       2.330   0.95
Household.lines_5     1       3.451       3.086       5.149       4.673       3.435   1.00
Household.lines_5     4       1.899       1.337       2.492       2.645       1.541   0.81
grid_1000_10000       1       1.607       1.564       2.281       2.070       1.617   1.01
grid_1000_10000       4       0.739       0.738       0.879       0.883       0.723   0.98
grid_4000_4000        1       3.362       3.367       8.099       6.226       3.484   1.04
grid_4000_4000        4       1.352       1.245       2.203       1.977       1.212   0.90
soc-LiveJournal1      1       0.904       1.004       0.956       0.908       0.943   1.04
soc-LiveJournal1      4       0.423       0.389       0.465       0.434       0.397   0.94

Geometric mean of time relative to fixed512 (lower is better):
  P=1: fixed512 1.000   fixed_best 0.961   authors 1.417   parallel 1.271   growth 0.991   
  P=4: fixed512 1.000   fixed_best 0.885   authors 1.247   parallel 1.223   growth 0.914   

(samples per config: 12)
```
