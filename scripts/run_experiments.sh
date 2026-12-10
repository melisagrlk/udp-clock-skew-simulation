#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mode=${1:-}
case "$mode" in
 smoke|duration|repeatability) ;;
 *) echo 'Usage: run_experiments.sh smoke|duration|repeatability' >&2; exit 1;;
esac
pids=()
cleanup(){ for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done; wait || true; }
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
for exe in udp_sender udp_receiver experiment_analysis; do
 [[ -x build/$exe ]] || { echo "Missing executable: $exe" >&2; exit 1; }
done
run_one(){
 local folder=$1 count=$2 interval=$3 jitter=$4 delay=$5 mean=$6 sd=$7 seed=$8
 local id skew offset pid receiver ready=0
 [[ ! -e "$folder" ]] || { echo "Output already exists: $folder" >&2; return 1; }
 mkdir -p "$folder"
 printf 'device_id,configured_skew_ppm,configured_offset_ns,packet_count,interval_ms,jitter_mode,delay_ns,mean_ns,stddev_ns,seed\n' > "$folder/configuration.csv"
 stdbuf -oL -eL ./build/udp_receiver "$((count*4))" 30 "$folder/receiver.csv" > "$folder/receiver.log" 2>&1 &
 receiver=$!; pids=("$receiver")
 for ((i=0;i<100;i++)); do
   if ! kill -0 "$receiver" 2>/dev/null; then cat "$folder/receiver.log" >&2; return 1; fi
   if [[ -s "$folder/receiver.csv" ]]; then ready=1; break; fi
   sleep 0.05
 done
 [[ $ready == 1 ]] || { echo 'Receiver readiness timeout' >&2; return 1; }
 while IFS=, read -r id skew offset; do
   [[ $id == device_id || -z $id ]] && continue
   printf '%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\n' "$id" "$skew" "$offset" "$count" "$interval" "$jitter" "$delay" "$mean" "$sd" "$((seed+id))" >> "$folder/configuration.csv"
   ./build/udp_sender "$id" "$skew" "$offset" "$count" "$interval" "$jitter" "$delay" "$mean" "$sd" "$((seed+id))" "$folder/device${id}.csv" > "$folder/device${id}.log" 2>&1 &
   pids+=("$!")
 done < data/day13/config/device_profiles.csv
 for pid in "${pids[@]:1}"; do wait "$pid"; done
 wait "$receiver"
 pids=()
 ./build/experiment_analysis "$folder/receiver.csv" data/day13/config/device_profiles.csv "$count" "$folder/analysis"
 touch "$folder/COMPLETE"
 echo "[PASS] $folder"
}
case "$mode" in
 smoke) run_one build/day13_smoke 220 100 uniform 5000000 0 1 900;;
 duration)
 while IFS=, read -r id minutes count interval jitter delay mean sd seed; do
 [[ $id == experiment_id || -z $id ]] && continue
 run_one "data/day13/duration/$id" "$count" "$interval" "$jitter" "$delay" "$mean" "$sd" "$seed"
 done < data/day13/config/duration_experiments.csv;;
 repeatability)
 while IFS=, read -r id repeats count interval jitter delay mean sd seed; do
 [[ $id == experiment_id || -z $id ]] && continue
 for ((r=1;r<=repeats;r++)); do
 run_one "data/day13/repeatability/${id}_$(printf '%02d' "$r")" "$count" "$interval" "$jitter" "$delay" "$mean" "$sd" "$((seed+10*r))"
 done
 done < data/day13/config/repeatability_experiments.csv;;
esac
