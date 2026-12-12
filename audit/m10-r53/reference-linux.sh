#!/usr/bin/env bash
# Independent reference runs. Icarus observes four-state ports through final;
# packaged Verilator supplies the packed signed-member check Icarus cannot build.
set -euo pipefail
out=${1:?new private reference root required}
probes=$(cd "$(dirname "$0")/probes" && pwd)
test -d "$(dirname "$out")" && test ! -e "$out"
mkdir "$out"
iverilog -V > "$out/iverilog-version.txt" 2>&1
verilator --version > "$out/verilator-version.txt" 2>&1
dpkg-query -W -f='${Package} ${Version}\n' verilator iverilog > "$out/package-versions.txt"
sha256sum /usr/bin/iverilog /usr/bin/vvp /usr/bin/verilator /usr/bin/verilator_bin /usr/share/verilator/include/verilated.h > "$out/binary-hashes.txt"
for name in xz_ports xselect_ports xz_eq_ports case_ports conditional_z; do
  mkdir "$out/$name"
  cp "$probes/$name.sv" "$out/$name/input.sv"
  case "$name" in
    xselect_ports)
      printf '%s\n' 'module ref_tb; wire result; top dut(result); final $display("unknown=%0d", result); endmodule' > "$out/$name/host.sv" ;;
    case_ports|conditional_z)
      printf '%s\n' 'module ref_tb; wire [2:0] result; top dut(result); final $display("code=%0d", result); endmodule' > "$out/$name/host.sv" ;;
    *)
      printf '%s\n' 'module ref_tb; wire eq, ne, unk; top dut(eq,ne,unk); final $display("eq=%0d neq=%0d unk=%0d", eq, ne, unk); endmodule' > "$out/$name/host.sv" ;;
  esac
  (cd "$out/$name" && iverilog -g2012 -s ref_tb -o reference.vvp input.sv host.sv > compile.stdout 2> compile.stderr)
  (cd "$out/$name" && vvp -N reference.vvp > run.stdout 2> run.stderr)
done
mkdir "$out/struct_array"
cp "$probes/struct_array.sv" "$out/struct_array/input.sv"
(cd "$out/struct_array" && verilator --binary --timing -Wno-fatal -CFLAGS -O3 --top-module top --Mdir obj input.sv > compile.stdout 2> compile.stderr)
(cd "$out/struct_array" && ./obj/Vtop > run.stdout 2> run.stderr)
