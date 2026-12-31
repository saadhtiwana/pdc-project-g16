#!/bin/bash
# Run on your MASTER node:   bash make_access.sh <elastic-ip>
# Creates access.txt: one long line that you paste into the Google Form. Keep it private, like a password.
set -e
cd "$(dirname "$0")"
IP="$1"
[ -z "$IP" ] && { echo "Usage: bash make_access.sh <elastic-ip>"; exit 1; }
K="${KUBECTL:-sudo k3s kubectl}"
$K apply -f grader-access.yaml
for i in $(seq 20); do
  TOKEN=$($K -n psl get secret grader-token -o jsonpath='{.data.token}' | base64 -d)
  [ -n "$TOKEN" ] && break; sleep 1
done
CA=$($K -n psl get secret grader-token -o jsonpath='{.data.ca\.crt}')
printf '{"server":"https://%s:6443","token":"%s","ca":"%s"}' "$IP" "$TOKEN" "$CA" | base64 | tr -d '\n' > access.txt
echo; echo "Done. Your access code is in access.txt ($(wc -c < access.txt) characters, one line)."
