FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
	make gcc libc6-dev gcc-aarch64-linux-gnu gcc-arm-none-eabi \
	u-boot-tools device-tree-compiler qemu-system-arm ipxe-qemu clang-format \
	&& rm -rf /var/lib/apt/lists/*
