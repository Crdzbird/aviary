#!/usr/bin/env bash
# Builds the JVM jar, then compiles and runs a program against it in an empty
# directory, as a consumer does.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
unset AVIARY_DYLIB
bash "$ROOT/scripts/jvm/build_jar.sh" > /dev/null
cp "$ROOT/dist/jvm/aviary-$(tr -d "[:space:]" < "$ROOT/VERSION").jar" "$WORK/aviary.jar"
cd "$WORK"
cat > App.java <<'JAVA'
import aviary.Aviary;
import java.util.HexFormat;

public class App {
    public static void main(String[] args) {
        try (Aviary aviary = new Aviary(); Aviary.Node node = aviary.createNode(1)) {
            String digest = HexFormat.of().formatHex(aviary.hash("abc".getBytes()));
            Aviary.Account alice = node.newAccount();
            node.credit(alice.address(), 100);
            node.submitTransfer(alice.secret(), new byte[32], 40, 0);
            System.out.println(digest + " " + node.produceBlock(1) + " " + node.balance(alice.address()));
        }
    }
}
JAVA
SEP=":"
[[ "${OS:-}" != Windows_NT ]] || SEP=";"
javac -cp aviary.jar App.java
GOT="$(java --enable-native-access=ALL-UNNAMED -cp "aviary.jar${SEP}." App | tr -d '\r')"
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60"
[[ "$GOT" == "$WANT" ]] || { echo "ERROR: the program printed '$GOT'" >&2; exit 1; }
echo "jar run ($(wc -c < aviary.jar | tr -d ' ') bytes)"
