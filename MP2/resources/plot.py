import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

def process_data(data):
    mean = np.mean(data)
    std_dev = np.std(data)
    return mean, std_dev

all_data = {
    "Frequent Pattern": [71.230, 79.870, 78.248, 62.588, 70.142],
    "Somewhat Frequent Pattern": [74.134, 59.560, 56.161, 59.140, 64.692],
    "Rare Pattern": [31.156, 42.657, 20.303, 22.156, 27.729],
    "Frequent Regex": [131.123, 117.631, 114.732, 111.221, 108.800],
    "Somewhat Frequent Regex": [97.031, 93.240, 105.099, 96.702, 98.643],
    "Rare Regex": [102.571, 107.011, 100.546, 111.091, 117.722]
}

results = {}
for pattern, data in all_data.items():
    results[pattern] = process_data(data)

patterns = list(results.keys())
means = [results[pattern][0] for pattern in patterns]
std_devs = [results[pattern][1] for pattern in patterns]

fig, ax = plt.subplots(figsize=(13, 10))

x = range(len(patterns))
ax.bar(x, means, yerr=std_devs, align='center', alpha=0.8, ecolor='black', capsize=10)

ax.set_xlabel('Query Patterns')
ax.set_ylabel('Average Query Latency (ms)')
ax.set_title('Average Query Latency with Standard Deviation')
ax.set_xticks(x)
ax.set_xticklabels(patterns, rotation=45, ha='right')

for i, (mean, std_dev) in enumerate(zip(means, std_devs)):
    ax.text(i, mean + std_dev + 1, f'{mean:.3f}\n± {std_dev:.3f}', ha='center', va='bottom')

plt.tight_layout()
plt.savefig('query_latency_plot.png')
plt.show()