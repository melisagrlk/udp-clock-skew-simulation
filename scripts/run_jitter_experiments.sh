#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
root=data/day09/experiments
pids=()
cleanup() { for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done; }
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
for exe in udp_sender udp_receiver test_csv_validation; do
  [[ -x build/$exe ]] || { echo "Missing executable: build/$exe" >&2; exit 1; }
done
mkdir -p "$root"
run_experiment() {
  local name=$1 mode=$2 delay=$3 mean=$4 stddev=$5
  local dir="$root/$name" id seed p failed=0
  local -a skews=(25 -15 50 -40) senders=()
  mkdir "$dir" || { echo "Experiment directory already exists or cannot be created: $dir" >&2; return 1; }
  printf 'experiment_id,device_id,configured_skew_ppm,configured_offset_ns,jitter_mode,delay_ns,mean_ns,stddev_ns,seed,packet_count,interval_ms\n' > "$dir/configuration.csv"
  for id in 1 2 3 4; do
    seed=$((42+id))
    printf '%s,%s,%s,0,%s,%s,%s,%s,%s,600,100\n' "$name" "$id" "${skews[id-1]}" "$mode" "$delay" "$mean" "$stddev" "$seed" >> "$dir/configuration.csv"
  done
  echo "===== $name ====="
  stdbuf -oL -eL ./build/udp_receiver 2400 60 "$dir/receiver.csv" > "$dir/receiver.log" 2>&1 &
  local receiver=$!
  pids=("$receiver")
  local ready=0
  for ((i=0;i<100;i++)); do
    if grep -q 'Listening on 127.0.0.1:9000' "$dir/receiver.log" && [[ -s "$dir/receiver.csv" ]]; then ready=1; break; fi
    kill -0 "$receiver" 2>/dev/null || break
    sleep 0.1
  done
  [[ $ready == 1 ]] || { echo "Receiver not ready; inspect $dir/receiver.log" >&2; return 1; }
  for id in 1 2 3 4; do
    seed=$((42+id))
    ./build/udp_sender "$id" "${skews[id-1]}" 0 600 100 "$mode" "$delay" "$mean" "$stddev" "$seed" "$dir/device$id.csv" > "$dir/device$id.log" 2>&1 &
    p=$!; senders+=("$p"); pids+=("$p")
  done
  for p in "${senders[@]}"; do wait "$p" || failed=1; done
  if (( failed )); then echo 'Sender failure; inspect logs' >&2; return 1; fi
  wait "$receiver" || { echo 'Receiver failure; inspect log' >&2; return 1; }
  pids=()
  ./build/test_csv_validation "$dir/receiver.csv"
  [[ $(wc -l < "$dir/receiver.csv") -eq 2401 ]]
  for id in 1 2 3 4; do
    [[ $(wc -l < "$dir/device$id.csv") -eq 601 ]]
    awk -F, -v id="$id" 'NR>1 {if (NF!=7 || $1!=id || $2!=NR-1 || $5-$4!=$6 || $7!=1) exit 1}' "$dir/device$id.csv"
    awk -F, -v id="$id" 'NR>1 && $2==id {n++} END {exit(n!=600)}' "$dir/receiver.csv"
  done
  echo "PASS: $name (2400 receiver records, 600 per sender)"
}
case "${1:-J0}" in
  J0) run_experiment J0_disabled disabled 0 0 1 ;;
  J1) run_experiment J1_constant_5ms constant 5000000 0 1 ;;
  J2) run_experiment J2_uniform_0_5ms uniform 500000 0 1 ;;
  J3) run_experiment J3_uniform_2ms uniform 2000000 0 1 ;;
  J4) run_experiment J4_uniform_5ms uniform 5000000 0 1 ;;
  J5) run_experiment J5_uniform_10ms uniform 10000000 0 1 ;;
  J6) run_experiment J6_normal normal 10000000 5000000 2000000 ;;
  *) echo 'Usage: run_jitter_experiments.sh [J0|J1|J2|J3|J4|J5|J6]' >&2; exit 1 ;;
esac
