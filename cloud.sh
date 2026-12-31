#!/bin/bash
# Turns two Ubuntu 24.04 machines into the dugout: k3s on both, a registry and Jenkins on the master.
# An older k3s on them is removed first.   bash cloud.sh MASTER_IP WORKER_IP KEY.pem
set -euo pipefail
cd "$(dirname "$0")"
MASTER=$1 WORKER=$2 KEY=$3
REPO=git@github.com:saadhtiwana/pdc-project-g16.git
on() { ssh -i "$KEY" -o StrictHostKeyChecking=accept-new "ubuntu@$1" "bash -euo pipefail -s" -- "${@:2}"; }

scp -q -i "$KEY" -o StrictHostKeyChecking=accept-new -r jenkins make_access.sh grader-access.yaml "ubuntu@$MASTER:"

PRIVATE=$(on "$MASTER" <<< "hostname -I | cut -d' ' -f1")
TOKEN=$(on "$MASTER" "$MASTER" <<'END'
exec 3>&1 >&2
[ -e /usr/local/bin/k3s-uninstall.sh ] && sudo k3s-uninstall.sh
curl -sfL https://get.k3s.io | sh -s - server --node-name pdc-g16-master --tls-san "$1" --disable traefik
sudo apt-get update -q && sudo apt-get install -yq docker.io
sudo cat /var/lib/rancher/k3s/server/node-token >&3
END
)

# Both machines pull our image from the registry on the master, under the same name.
mirror() { printf 'mirrors:\n  "localhost:5000":\n    endpoint: ["http://%s:5000"]\n' "$PRIVATE"; }
mirror | ssh -i "$KEY" "ubuntu@$MASTER" "sudo tee /etc/rancher/k3s/registries.yaml && sudo systemctl restart k3s"
mirror | ssh -i "$KEY" -o StrictHostKeyChecking=accept-new "ubuntu@$WORKER" "
    [ -e /usr/local/bin/k3s-agent-uninstall.sh ] && sudo k3s-agent-uninstall.sh
    sudo mkdir -p /etc/rancher/k3s && sudo tee /etc/rancher/k3s/registries.yaml
    curl -sfL https://get.k3s.io | K3S_URL=https://$PRIVATE:6443 K3S_TOKEN=$TOKEN sh -s - agent --node-name pdc-g16-worker"

on "$MASTER" "$MASTER" "$REPO" <<'END'
sudo k3s kubectl apply --server-side -f https://raw.githubusercontent.com/kubeflow/mpi-operator/v0.6.0/deploy/v2beta1/mpi-operator.yaml
bash make_access.sh "$1"
# Made here, and they never leave this machine. GitHub only gets the public half of the key.
umask 077
[ -e jenkins-password ] || openssl rand -hex 16 > jenkins-password
[ -e github-key ] || ssh-keygen -q -t ed25519 -N '' -C jenkins-g16 -f github-key
sudo docker run -d --name registry --restart unless-stopped -p 5000:5000 registry:2
sudo docker build -q -t jenkins jenkins
sudo docker run -d --name jenkins --restart unless-stopped --network host \
    -e JENKINS_PASSWORD="$(cat jenkins-password)" -e JENKINS_URL="http://$1:8080/" -e REPO="$2" \
    -v "$PWD/github-key:/run/secrets/github:ro" -v jenkins:/var/jenkins_home \
    -v /var/run/docker.sock:/var/run/docker.sock \
    -v /usr/local/bin/k3s:/usr/local/bin/kubectl:ro -v /etc/rancher/k3s/k3s.yaml:/root/.kube/config:ro jenkins
echo; echo "Give this key read access to the repository:"; cat github-key.pub
END
