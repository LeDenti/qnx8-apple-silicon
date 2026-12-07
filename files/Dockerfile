# Lean x86_64 build host for QNX SDP 8.0 (Ubuntu 22.04 is a supported host).
# Replaces the vendor image: no ROS 2 repository, no PPA, nothing we do not use.
FROM --platform=linux/amd64 ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build git python3 file ca-certificates openssh-client rsync \
    && rm -rf /var/lib/apt/lists/*
ARG USER_NAME
ARG USER_ID
ARG GROUP_ID
RUN groupadd --gid ${GROUP_ID} qnxdev || true \
 && useradd --uid ${USER_ID} --gid ${GROUP_ID} --no-log-init --create-home ${USER_NAME}
USER ${USER_NAME}
WORKDIR /home/${USER_NAME}
RUN echo '[ -f ~/qnx800/qnxsdp-env.sh ] && source ~/qnx800/qnxsdp-env.sh >/dev/null' >> ~/.bashrc
CMD ["/bin/bash"]
