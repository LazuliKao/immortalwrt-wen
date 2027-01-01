RAMFS_COPY_BIN='nandwrite flash_erase'

REQUIRE_IMAGE_METADATA=1

# Detect running flash layout:
#  - ZWRT / zwrt-uboot layout: raw `kernel` MTD + shared `ubi` MTD
#  - BootWeb layout: `kernel2` UBI MTD with kernel stored inside UBI
zx279133_detect_layout() {
	ZX_PART_LAYOUT=""

	if [ -n "$(find_mtd_index kernel)" ] && [ -n "$(find_mtd_index ubi)" ]; then
		CI_KERNPART="kernel"
		CI_UBIPART="ubi"
		CI_ROOTPART="rootfs"
		unset CI_SKIP_KERNEL_MTD
		ZX_PART_LAYOUT="zwrt-uboot"
		return 0
	fi

	if [ -n "$(find_mtd_index kernel2)" ]; then
		CI_UBIPART="kernel2"
		CI_KERNPART="kernel"
		CI_ROOTPART="rootfs"
		CI_SKIP_KERNEL_MTD=1
		ZX_PART_LAYOUT="bootweb"
		return 0
	fi

	return 1
}

zx279133_image_layout() {
	local img="$1"
	local cmd board_dir dtb="/tmp/zx279133-image.dtb"

	cmd="$(identify_if_gzip "$img")cat"
	board_dir="$($cmd < "$img" | tar tf - 2>/dev/null | grep -m 1 '^sysupgrade-.*/$')"
	board_dir="${board_dir%/}"
	[ -n "$board_dir" ] || return 1

	if ! $cmd < "$img" | tar xOf - "$board_dir/dtb" > "$dtb" 2>/dev/null; then
		rm -f "$dtb"
		return 1
	fi
	if [ ! -s "$dtb" ]; then
		rm -f "$dtb"
		return 1
	fi

	if strings "$dtb" 2>/dev/null | grep -Fxq kernel2; then
		echo bootweb
	elif strings "$dtb" 2>/dev/null | grep -Fxq kernel; then
		echo zwrt-uboot
	fi
	rm -f "$dtb"
}

zx279133_check_image_layout() {
	local img="$1"
	local img_layout

	img_layout="$(zx279133_image_layout "$img")"
	[ -n "$img_layout" ] || return 0

	if [ "$img_layout" != "$ZX_PART_LAYOUT" ]; then
		echo "image flash layout ($img_layout) does not match running layout ($ZX_PART_LAYOUT)" >&2
		return 1
	fi

	return 0
}

zx279133_check_kernel_size() {
	local img="$1"
	local kmtd kpart_sz cmd board_dir kimg_sz

	kmtd="$(find_mtd_index kernel)"
	[ -n "$kmtd" ] && [ -r "/sys/class/mtd/mtd${kmtd}/size" ] || return 0
	kpart_sz="$(cat "/sys/class/mtd/mtd${kmtd}/size" 2>/dev/null)"
	[ -n "$kpart_sz" ] && [ "$((kpart_sz))" -gt 0 ] || return 0

	cmd="$(identify_if_gzip "$img")cat"
	board_dir="$($cmd < "$img" | tar tf - 2>/dev/null | grep -m 1 '^sysupgrade-.*/$')"
	board_dir="${board_dir%/}"
	[ -n "$board_dir" ] || return 0

	kimg_sz="$( ($cmd < "$img" | tar xOf - "$board_dir/kernel" | wc -c) 2>/dev/null )"
	if [ -n "$kimg_sz" ] && [ "$((kimg_sz))" -gt "$((kpart_sz))" ]; then
		echo "FIT kernel ($kimg_sz bytes) exceeds kernel partition ($kpart_sz bytes)" >&2
		return 1
	fi

	return 0
}

platform_check_image() {
	[ "$#" -gt 1 ] && return 1

	local board="$(board_name)"
	if ! zx279133_detect_layout; then
		echo "unsupported MTD layout: neither kernel+ubi nor kernel2 found" >&2
		return 1
	fi

	zx279133_check_image_layout "$1" || return 1

	nand_do_platform_check "$board" "$1" || return 1

	if [ "$CI_UBIPART" = "ubi" ]; then
		zx279133_check_kernel_size "$1" || return 1
	fi

	return 0
}

platform_do_upgrade() {
	local board="$(board_name)"

	if ! zx279133_detect_layout; then
		echo "unsupported MTD layout: neither kernel+ubi nor kernel2 found" >&2
		return 1
	fi

	case "$board" in
		zte,g7611v2|\
		zte,g7615av5|\
		zte,zxhn-g7615av5)
			nand_do_upgrade "$1"
			;;
		*)
			nand_do_upgrade "$1"
			;;
	esac
}
