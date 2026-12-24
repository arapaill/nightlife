# Runs in the container of docker/Dockerfile: ./docker/run.sh make
CROSS_A53 ?= aarch64-linux-gnu-
CROSS_M33 ?= arm-none-eabi-

A53_FLAGS := -O3 -mcpu=cortex-a53 -ffreestanding -fno-pic -fno-pie -fno-stack-protector \
	-fno-tree-loop-distribute-patterns -nostdlib -static -mno-outline-atomics \
	-Wall -Wno-psabi -Wno-unused-function -Wl,--no-warn-rwx-segments
M33_FLAGS := -O2 -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -ffreestanding -nostdlib -Wall
A53_DEPS := a53/start.S a53/lib.c a53/os.ld $(wildcard a53/*.h)

all: nightlife.itb hello.itb
tools: hunt funnel selftest

mcu.elf: mcu/main.c mcu/ram.ld
	$(CROSS_M33)gcc $(M33_FLAGS) -T mcu/ram.ld mcu/main.c -o $@
mcu.bin: mcu.elf
	$(CROSS_M33)objcopy -O binary $< $@

%.elf: a53/%.c $(A53_DEPS) mcu.bin
	$(CROSS_A53)gcc $(A53_FLAGS) -T a53/os.ld a53/start.S a53/lib.c $< -o $@
%-qemu.elf: a53/%.c $(A53_DEPS) mcu.bin
	$(CROSS_A53)gcc $(A53_FLAGS) -DQEMU -T a53/os.ld a53/start.S a53/lib.c $< -o $@
%.img: %.elf
	$(CROSS_A53)objcopy -O binary $< $@
%.itb: fit/%.its %.img fit/empty.dtb
	mkimage -f $< $@
fit/empty.dtb: fit/empty.dts
	dtc -O dtb -o $@ $<

qemu: nightlife-qemu.img
	qemu-system-aarch64 -M virt -cpu cortex-a53 -smp 4 -m 3G -nographic -kernel $<

# Needs a CPU with 128-bit vectors, so any x86-64 or arm64 PC.
hunt funnel selftest: %: host/%.c a53/life.h a53/pred.h
	gcc -O3 -march=native -Wall -Wno-psabi $< -o $@

clean:
	rm -f *.elf *.img *.itb *.bin fit/empty.dtb hunt funnel selftest

.PHONY: all tools qemu clean
.SECONDARY:
