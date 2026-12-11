import csv
import subprocess
import sys

nodes = sys.argv[2] if len(sys.argv) > 2 else "12"
epsilon = sys.argv[3] if len(sys.argv) > 3 else "1e-10"

writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("repeat", "ranks", "N", "epsilon", "iterations", "T_mid", "seconds"))
for repeat, order in enumerate(((1, 2, 4, 8), (8, 4, 2, 1), (2, 8, 1, 4)), 1):
    for ranks in order:
        cmd = ["mpiexec", "-n", str(ranks), sys.argv[1], nodes, epsilon]
        run = subprocess.run(cmd, check=True, stdout=subprocess.PIPE, text=True)
        data = dict(item.split("=") for item in run.stdout.strip().split())
        writer.writerow((repeat, ranks, data["N"], epsilon, data["iterations"],
                         data["T_mid"], data["seconds"]))
        sys.stdout.flush()
