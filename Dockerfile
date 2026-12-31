# One image for both jobs: the engine on the two machines, and the captain's page.
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ libopenmpi-dev openmpi-bin openssh-server python3 && rm -rf /var/lib/apt/lists/*
# The machines of an MPIJob start each other over ssh, and they have never met before.
RUN mkdir -p /run/sshd && printf 'StrictHostKeyChecking no\nUserKnownHostsFile /dev/null\nLogLevel ERROR\n' >> /etc/ssh/ssh_config && echo 'StrictModes no' >> /etc/ssh/sshd_config
ENV OMPI_ALLOW_RUN_AS_ROOT=1 OMPI_ALLOW_RUN_AS_ROOT_CONFIRM=1
WORKDIR /app
COPY engine engine
# There is no GPU here, so skip that line.
RUN cd engine && grep -v nvcc build.sh | bash -e
COPY . .
