#!/usr/bin/env bash
# Compila cada programa de tests/interpreter com javac --release 8, roda na JVM real e na nossa
# e compara a saída padrão, a saída de erro (primeira linha) e o código de saída.
set -u
cd "$(dirname "$0")/../.."
JVM=./jvm; [ -x ./jvm.exe ] && JVM=./jvm.exe
OUT=build/interp; rm -rf "$OUT"; mkdir -p "$OUT"
unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS
pass=0; fail=0
for src in tests/interpreter/*.java; do
  name=$(basename "$src" .java)
  dir="$OUT/$name"; mkdir -p "$dir"
  javac -nowarn --release 8 -d "$dir" "$src" 2>/dev/null || { echo "FAIL $name (javac)"; fail=$((fail+1)); continue; }
  java -Dfile.encoding=UTF-8 -Dstdout.encoding=UTF-8 -Dstderr.encoding=UTF-8 -cp "$dir" "$name" > "$dir/esperado.out" 2> "$dir/esperado.err"; e1=$?
  "$JVM" --interpreter "$dir" "$name" > "$dir/obtido.out" 2> "$dir/obtido.err"; e2=$?
  if cmp -s "$dir/esperado.out" "$dir/obtido.out" && [ $e1 -eq $e2 ] && \
     [ "$(head -1 "$dir/esperado.err")" = "$(head -1 "$dir/obtido.err")" ]; then
    echo "PASS $name"; pass=$((pass+1))
  else
    echo "FAIL $name (saída: $e1 vs $e2)"; diff "$dir/esperado.out" "$dir/obtido.out" | head -20
    diff <(head -1 "$dir/esperado.err") <(head -1 "$dir/obtido.err")
    fail=$((fail+1))
  fi
done
# .class do professor (exemplos.rar): só os que têm main
for cf in tests/exemplos_professor/*.class; do
  name=$(basename "$cf" .class)
  "$JVM" --viewer "$cf" 2>/dev/null | grep -q '^  main : (\[Ljava/lang/String;)V' || continue
  dir=tests/exemplos_professor
  java -Dfile.encoding=UTF-8 -Dstdout.encoding=UTF-8 -cp "$dir" "$name" > "$OUT/$name.esperado" 2>/dev/null; e1=$?
  "$JVM" --interpreter "$dir" "$name" > "$OUT/$name.obtido" 2>/dev/null; e2=$?
  if cmp -s "$OUT/$name.esperado" "$OUT/$name.obtido" && [ $e1 -eq $e2 ]; then
    echo "PASS $name (professor)"; pass=$((pass+1))
  else
    echo "FAIL $name (professor)"; diff "$OUT/$name.esperado" "$OUT/$name.obtido" | head -20; fail=$((fail+1))
  fi
done
# Java 2 com jsr/ret (finally do javac antigo), gerado byte a byte
mkdir -p "$OUT/jsr"; python3 tests/scripts/make_jsr_fixture.py "$OUT/jsr/Jsr.class"
if [ "$("$JVM" --interpreter "$OUT/jsr" Jsr)" = "16" ]; then echo "PASS Jsr (jsr/ret)"; pass=$((pass+1)); else echo "FAIL Jsr (jsr/ret)"; fail=$((fail+1)); fi
echo "$pass passaram, $fail falharam"
[ $fail -eq 0 ]
