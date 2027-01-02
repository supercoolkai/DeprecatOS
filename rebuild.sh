set -e

rm -rf build
rm -rf iso

cmake -B build -G "Unix Makefiles"

user_cc() {
  gcc -m32 -O2 -mgeneral-regs-only -ffreestanding -fno-pie \
    -fno-stack-protector -c "$1" -o "$2" -I user -I kernel -I etc/lib -Wall
}

user_cc user/shell/crt0.S build/crt0.o

lib_objs=()
main_objs=()
while IFS= read -r f; do
  o="build/${f%.c}.o"
  mkdir -p "$(dirname "$o")"
  user_cc "$f" "$o"
  if nm -g --defined-only "$o" | grep -q ' T main$'; then
    main_objs+=("$o")
  else
    lib_objs+=("$o")
  fi
done < <((
  find user -name '*.c'
  find user -name '*.S' ! -path user/shell/crt0.S
  find etc/lib -name '*.c'
) | sort)

ar qcs build/libuser.a "${lib_objs[@]}"

mkdir -p iso/bin/

for o in "${main_objs[@]}"; do
  name="$(basename "$o" .o)"
  if [ -e "iso/bin/$name" ]; then
    echo "rebuild.sh: two programs named $name" >&2
    exit 1
  fi
  ld -m elf_i386 -T user/shell/shell.ld build/crt0.o \
    "$o" build/libuser.a -o "iso/bin/$name"
done

cmake --build build

mkdir -p iso/boot/grub
cp build/deprecatos.elf iso/boot/
awk '{ print } /^ *multiboot / { while ((getline n < "/dev/stdin") > 0) print "  module /bin/" n " /bin/" n }' \
  kernel/grub.cfg < <(ls iso/bin) >iso/boot/grub/grub.cfg
grub-mkrescue -o deprecatos.iso iso
