import csv
import random
import subprocess
import sys

nodes = sys.argv[2] if len(sys.argv) > 2 else "12"
epsilon = sys.argv[3] if len(sys.argv) > 3 else "1e-10"

writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("repeat", "ranks", "N", "epsilon", "iterations", "T_mid", "seconds"))
rng = random.Random(193)
for repeat in range(1, 4):
    order = list(range(1, 11))
    rng.shuffle(order)
    for ranks in order:
        cmd = ["mpiexec", "-n", str(ranks), sys.argv[1], nodes, epsilon]
        run = subprocess.run(cmd, check=True, stdout=subprocess.PIPE, text=True)
        data = dict(item.split("=") for item in run.stdout.strip().split())
        writer.writerow((repeat, ranks, data["N"], epsilon, data["iterations"],
                         data["T_mid"], data["seconds"]))
        sys.stdout.flush()
