#!/bin/bash

# ============================================================
#   KOMPLEXNÍ TESTY PRO flows.c (kombinace + edge cases)
# ============================================================

# Nepoužívám `set -e`, protože potřebujeme pracovat s chybovými
# kódy z programu a nesmí nás to vykopnout při očekávaném failu.

GREEN='\033[0;32m'
RED='\033[0;31m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

# ------------------------------------------------------------
# Pomocné funkce
# ------------------------------------------------------------

check_test() {
    local test_name="$1"
    local actual_file="$2"
    local expected_file="$3"

    if diff -w "$actual_file" "$expected_file" > /dev/null; then
        echo -e "${GREEN}[OK] ${test_name}${NC}"
    else
        echo -e "${RED}[FAIL] ${test_name}${NC}"
        echo -e "${YELLOW}   Očekáváno:${NC}"
        sed 's/^/   /' "$expected_file"
        echo -e "${YELLOW}   Získáno:${NC}"
        sed 's/^/   /' "$actual_file"
    fi
}

check_exit_code() {
    local test_name="$1"
    local code="$2"
    local should_fail="$3"

    if [ "$should_fail" -eq 1 ]; then
        if [ "$code" -ne 0 ]; then
            echo -e "${GREEN}[OK] ${test_name} (správně selhal, exit code $code)${NC}"
        else
            echo -e "${RED}[FAIL] ${test_name} (měl selhat, ale vrátil 0)${NC}"
        fi
    else
        if [ "$code" -eq 0 ]; then
            echo -e "${GREEN}[OK] ${test_name}${NC}"
        else
            echo -e "${RED}[FAIL] ${test_name} (selhal s kódem $code)${NC}"
        fi
    fi
}

# Počet řádků clusterů
check_cluster_count() {
    local test_name="$1"
    local actual_file="$2"
    local expected_count="$3"
    local actual_count
    actual_count=$(grep -c "^cluster" "$actual_file")

    if [ "$actual_count" -eq "$expected_count" ]; then
         echo -e "${GREEN}[OK] ${test_name} (Count: $actual_count)${NC}"
    else
         echo -e "${RED}[FAIL] ${test_name} (Count mismatch: exp $expected_count, got $actual_count)${NC}"
    fi
}

# Kontrola řazení pomocí Pythonu (shluky i ID uvnitř)
check_sorting() {
    local test_name="$1"
    local file="$2"

    python3 - "$file" << 'EOF'
import sys

# očekáváme: argv[1] = název souboru
if len(sys.argv) < 2:
    print("No filename passed to Python", file=sys.stderr)
    sys.exit(99)

fname = sys.argv[1]

last_first_id = -1
line_num = 0

with open(fname, "r") as f:
    for line in f:
        line_num += 1
        line = line.strip()
        if not line or line == "Clusters:":
            continue
        if not line.startswith("cluster"):
            continue

        try:
            # Formát: "cluster X: ID1 ID2 ..."
            parts = line.split(":")
            ids = [int(x) for x in parts[1].split()]
            if not ids:
                continue

            # 1) ID ve shluku musí být seřazené
            if ids != sorted(ids):
                print(f"   [!] Error on line {line_num}: IDs not sorted {ids}")
                sys.exit(3)

            # 2) Shluky musí být seřazené podle prvního ID
            current_first_id = ids[0]
            if current_first_id < last_first_id:
                print(f"   [!] Error on line {line_num}: Cluster order violation ({current_first_id} < {last_first_id})")
                sys.exit(4)

            last_first_id = current_first_id

        except ValueError:
            # kdyby se tam náhodou objevilo něco, co nejde přetypovat na int
            continue

sys.exit(0)
EOF

    local ret=$?
    if [ $ret -eq 0 ]; then
        echo -e "${GREEN}[OK] ${test_name} (Sorting verified)${NC}"
    else
        echo -e "${RED}[FAIL] ${test_name} (Sorting error)${NC}"
    fi
}



# Generátor větších dat (převzaté z test.sh)
generate_big_data() {
    local filename="$1"
    local count="$2"
    echo "Generuji data ($count záznamů)..."
    echo "count=$count" > "$filename"
    for ((i=1; i<=count; i++)); do
        local b=$(( 1000 + (i * 17 % 5000) ))
        local t=$(( 5 + (i % 50) ))
        local pkts=$(( 5 + (i % 20) ))
        local d_raw=$(( 1 + (i % 99) ))
        local d
        d=$(printf "0.%02d" $d_raw)
        local ip_suffix=$(( i % 255 ))
        echo "$i 10.0.0.$ip_suffix 10.0.1.$ip_suffix $b $t $pkts $d" >> "$filename"
    done
}

# ------------------------------------------------------------
# Kompilace
# ------------------------------------------------------------

echo -e "${BLUE}=======================================${NC}"
echo -e "${BLUE}   KOMPLEXNÍ TESTY PRO FLOWS (ALL)    ${NC}"
echo -e "${BLUE}=======================================${NC}"

SRC="./src/flows.c"
BIN="./flows"

if [ ! -f "$SRC" ]; then
    echo -e "${RED}Soubor $SRC nenalezen (spusť z rootu projektu).${NC}"
    exit 1
fi

rm -f "$BIN"
cc -std=c11 -Wall -Wextra -Werror -pedantic "$SRC" -o "$BIN" -lm
if [ ! -x "$BIN" ]; then
    echo -e "${RED}Kompilace selhala.${NC}"
    exit 1
fi
echo -e "${GREEN}Kompilace OK.${NC}\n"

# Dočasné soubory
TMPOUT=$(mktemp)
TMPEX=$(mktemp)
TMPIN=$(mktemp)

# ------------------------------------------------------------
# SKUPINA 1: Oficiální příklad (z obou skriptů)
# ------------------------------------------------------------
echo -e "${BLUE}--- SKUPINA 1: Příklad ze zadání ---${NC}"

cat > "$TMPIN" <<EOF
count=4
10 192.168.1.1 192.168.1.2 2000 10 20 0.05
11 10.0.0.5    10.0.0.6    4000 20 30 0.07
12 192.168.2.1 192.168.2.3 1500 8  10 0.03
13 172.16.0.10 172.16.0.11 6000 25 45 0.06
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 12
cluster 1: 11 13
EOF

"$BIN" "$TMPIN" 2 1.0 1.0 1.0 1.0 > "$TMPOUT" 2>/dev/null || true
check_test "Oficiální příklad" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 2: Váhy (b, t, s) – kombinace obou skriptů
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 2: Logika a výpočty (váhy) ---${NC}"

cat > "$TMPIN" <<EOF
count=4
10 0.0.0.0 0.0.0.0 1000 10 10 0.5
20 0.0.0.0 0.0.0.0 200  10 2  0.5
30 0.0.0.0 0.0.0.0 5000 50 1  0.5
40 0.0.0.0 0.0.0.0 1000 90 10 0.9
EOF

# b
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 40
cluster 1: 20
cluster 2: 30
EOF
"$BIN" "$TMPIN" 3 1.0 0 0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Váha 'b' (total_bytes)" "$TMPOUT" "$TMPEX"

# t
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 20
cluster 1: 30
cluster 2: 40
EOF
"$BIN" "$TMPIN" 3 0 1.0 0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Váha 't' (flow_duration)" "$TMPOUT" "$TMPEX"

# s (avg_packet_len)
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 20 40
cluster 1: 30
EOF
"$BIN" "$TMPIN" 2 0 0 0 1.0 > "$TMPOUT" 2>/dev/null || true
check_test "Váha 's' (průměrná délka paketu)" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 3: Kombinované váhy
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 3: Kombinované váhy ---${NC}"

cat > "$TMPIN" <<EOF
count=3
10 0.0.0.0 0.0.0.0 100 10 1 0.0
20 0.0.0.0 0.0.0.0 100 12 1 0.0
30 0.0.0.0 0.0.0.0 200 10 1 0.0
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 20
cluster 1: 30
EOF
"$BIN" "$TMPIN" 2 1.0 1.0 0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Kombinace vah (Bytes + Time)" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 4: Řazení – ID uvnitř a shluky mezi sebou
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 4: Řazení výstupu ---${NC}"

cat > "$TMPIN" <<EOF
count=3
50 0.0.0.0 0.0.0.0 100 10 1 0.0
10 0.0.0.0 0.0.0.0 100 10 1 0.0
30 0.0.0.0 0.0.0.0 900 90 1 0.0
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 50
cluster 1: 30
EOF
"$BIN" "$TMPIN" 2 1.0 0 0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Řazení ID a shluků" "$TMPOUT" "$TMPEX"

# Edge: N = počet toků, N = 1, single flow
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10
cluster 1: 30
cluster 2: 50
EOF
"$BIN" "$TMPIN" 3 1 1 1 1 > "$TMPOUT" 2>/dev/null || true
check_test "N = počet toků (seřazený výpis)" "$TMPOUT" "$TMPEX"

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 30 50
EOF
"$BIN" "$TMPIN" 1 1 1 1 1 > "$TMPOUT" 2>/dev/null || true
check_test "N = 1 (vše v jednom shluku)" "$TMPOUT" "$TMPEX"

cat > "$TMPIN" <<EOF
count=1
99 1.1.1.1 2.2.2.2 500 5 10 0.5
EOF
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 99
EOF
"$BIN" "$TMPIN" 1 1 1 1 1 > "$TMPOUT" 2>/dev/null || true
check_test "Soubor s jediným tokem" "$TMPOUT" "$TMPEX"

# N nezadáno (podle zadání: shluky po jednom toku)
cat > "$TMPIN" <<EOF
count=3
10 0.0.0.0 0.0.0.0 100 10 1 0.0
30 0.0.0.0 0.0.0.0 200 20 1 0.0
50 0.0.0.0 0.0.0.0 300 30 1 0.0
EOF
cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10
cluster 1: 30
cluster 2: 50
EOF
"$BIN" "$TMPIN" > "$TMPOUT" 2>/dev/null || true
check_test "N nezadáno (shluky po jednom toku)" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 5: Vlastnosti single-linkage (řetězení)
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 5: Single Linkage (řetězení) ---${NC}"

cat > "$TMPIN" <<EOF
count=4
10 0.0.0.0 0.0.0.0 100 0 1 0.0
20 0.0.0.0 0.0.0.0 102 0 1 0.0
30 0.0.0.0 0.0.0.0 104 0 1 0.0
40 0.0.0.0 0.0.0.0 200 0 1 0.0
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 20 30
cluster 1: 40
EOF

"$BIN" "$TMPIN" 2 1.0 0 0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Single Linkage (řetězení)" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 6: Identické toky a float přesnost
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 6: Identické toky + float ---${NC}"

# Identické toky
cat > "$TMPIN" <<EOF
count=3
50 0.0.0.0 0.0.0.0 500 50 1 0.5
5  0.0.0.0 0.0.0.0 500 50 1 0.5
99 0.0.0.0 0.0.0.0 900 90 1 0.9
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 5 50
cluster 1: 99
EOF

"$BIN" "$TMPIN" 2 1.0 1.0 1.0 1.0 > "$TMPOUT" 2>/dev/null || true
check_test "Identické toky (distance 0)" "$TMPOUT" "$TMPEX"

# Float přesnost (d)
cat > "$TMPIN" <<EOF
count=3
10 0.0.0.0 0.0.0.0 0 0 1 0.001
20 0.0.0.0 0.0.0.0 0 0 1 0.002
30 0.0.0.0 0.0.0.0 0 0 1 0.500
EOF

cat > "$TMPEX" <<EOF
Clusters:
cluster 0: 10 20
cluster 1: 30
EOF

"$BIN" "$TMPIN" 2 0 0 1.0 0 > "$TMPOUT" 2>/dev/null || true
check_test "Přesnost floatu (malé rozdíly)" "$TMPOUT" "$TMPEX"

# ------------------------------------------------------------
# SKUPINA 7: Stabilita – 0 paketů
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 7: Stabilita při 0 paketech ---${NC}"

cat > "$TMPIN" <<EOF
count=1
99 0.0.0.0 0.0.0.0 0 10 0 0.0
EOF

"$BIN" "$TMPIN" 1 1 1 1 1 > /dev/null 2>&1
check_exit_code "0 paketů (nespadne)" $? 0

# ------------------------------------------------------------
# SKUPINA 8: Chybové stavy + edge cases podle flows.c
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 8: Chybové stavy & edge cases ---${NC}"

# 8.1: Program bez argumentů
"$BIN" > /dev/null 2>&1
check_exit_code "Žádné argumenty" $? 1

# 8.2: Neexistující soubor
"$BIN" neexistuje.txt 2 1 1 1 1 > /dev/null 2>&1
check_exit_code "Neexistující soubor" $? 1

# 8.3: Záporné N
cat > "$TMPIN" <<EOF
count=1
1 0.0.0.0 0.0.0.0 100 10 1 0.1
EOF
"$BIN" "$TMPIN" -5 1 1 1 1 > /dev/null 2>&1
check_exit_code "Záporné N" $? 1

# 8.4: N = 0 (je bráno jako nevalidní N v parse_input)
"$BIN" "$TMPIN" 0 1 1 1 1 > /dev/null 2>&1
check_exit_code "N = 0 (explicitně)" $? 1

# 8.5: Chybějící argumenty pro váhy
"$BIN" "$TMPIN" 2 1 1 > /dev/null 2>&1
check_exit_code "Chybějící argumenty pro váhy" $? 1

# 8.6: count=0 v hlavičce
cat > "$TMPIN" <<EOF
count=0
EOF
"$BIN" "$TMPIN" 1 1 1 1 1 > /dev/null 2>&1
check_exit_code "count=0 v souboru" $? 1

# 8.7: Méně řádků, než udává count
cat > "$TMPIN" <<EOF
count=3
10 0.0.0.0 0.0.0.0 100 10 1 0.1
20 0.0.0.0 0.0.0.0 200 20 2 0.2
EOF
"$BIN" "$TMPIN" 2 1 1 1 1 > /dev/null 2>&1
check_exit_code "Méně řádků než count" $? 1

# 8.8: Více řádků, než udává count
cat > "$TMPIN" <<EOF
count=2
10 0.0.0.0 0.0.0.0 100 10 1 0.1
20 0.0.0.0 0.0.0.0 200 20 2 0.2
30 0.0.0.0 0.0.0.0 300 30 3 0.3
EOF
"$BIN" "$TMPIN" 2 1 1 1 1 > /dev/null 2>&1
check_exit_code "Více řádků než count" $? 1

# 8.9: Malformovaný řádek (málo sloupců)
cat > "$TMPIN" <<EOF
count=2
10 0.0.0.0 0.0.0.0 100 10 1 0.1
20 0.0.0.0 0.0.0.0 200 20
EOF
"$BIN" "$TMPIN" 2 1 1 1 1 > /dev/null 2>&1
check_exit_code "Malformovaný řádek (málo polí)" $? 1

# 8.10: Záporné hodnoty (total_bytes < 0)
cat > "$TMPIN" <<EOF
count=1
10 0.0.0.0 0.0.0.0 -100 10 1 0.1
EOF
"$BIN" "$TMPIN" 1 1 1 1 1 > /dev/null 2>&1
check_exit_code "Záporné hodnoty v datech" $? 1

# 8.11: Duplicitní flow_id (zachytí check_flow_id_unique)
cat > "$TMPIN" <<EOF
count=2
10 0.0.0.0 0.0.0.0 100 10 1 0.1
10 0.0.0.0 0.0.0.0 200 20 2 0.2
EOF
"$BIN" "$TMPIN" 2 1 1 1 1 > /dev/null 2>&1
check_exit_code "Duplicitní flow_id" $? 1

# 8.12: N > počet toků – podle zadání by to mělo být nevalidní.
cat > "$TMPIN" <<EOF
count=2
10 0.0.0.0 0.0.0.0 100 10 1 0.1
20 0.0.0.0 0.0.0.0 200 20 2 0.2
EOF
"$BIN" "$TMPIN" 5 1 1 1 1 > /dev/null 2>&1
check_exit_code "N > počet toků (mělo by být nevalidní)" $? 1

# ------------------------------------------------------------
# SKUPINA 9: Stress testy + validace řazení
# ------------------------------------------------------------
echo -e "\n${BLUE}--- SKUPINA 9: Stress testy & řazení ---${NC}"

DATA_100="data_100.txt"
DATA_1K="data_1k.txt"
DATA_10K="data_10k.txt"
DATA_100K="data_100k.txt"

generate_big_data "$DATA_100" 100
generate_big_data "$DATA_1K" 1000
generate_big_data "$DATA_10K" 10000
generate_big_data "$DATA_100K" 100000

echo -e "\n${YELLOW}[100 items] N=100 (bez merge)${NC}"
time "$BIN" "$DATA_100" 100 1 1 1 1 > out_100_full.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100 full)" out_100_full.txt 100
    check_sorting       "Sorting check (100 full)" out_100_full.txt
else
    echo -e "${RED}[FAIL] Crash (100 full)${NC}"
fi

echo -e "\n${YELLOW}[100 items] N=10 (partial)${NC}"
time "$BIN" "$DATA_100" 10 1 1 1 1 > out_100.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100 N=10)" out_100.txt 10
    check_sorting       "Sorting check (100 N=10)" out_100.txt
else
    echo -e "${RED}[FAIL] Crash (100 N=10)${NC}"
fi

echo -e "\n${YELLOW}[100 items] N=1 (full merge)${NC}"
time "$BIN" "$DATA_100" 1 1 1 1 1 > out_100_1.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100 N=1)" out_100_1.txt 1
    check_sorting       "Sorting check (100 N=1)" out_100_1.txt
else
    echo -e "${RED}[FAIL] Crash (100 N=1)${NC}"
fi

echo -e "\n${YELLOW}[1k items] N=1000 (bez merge)${NC}"
time "$BIN" "$DATA_1K" 1000 1 1 1 1 > out_1k_full.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (1k full)" out_1k_full.txt 1000
    check_sorting       "Sorting check (1k full)" out_1k_full.txt
else
    echo -e "${RED}[FAIL] Crash (1k full)${NC}"
fi

echo -e "\n${YELLOW}[1k items] N=50 (partial)${NC}"
time "$BIN" "$DATA_1K" 50 1 1 1 1 > out_1k.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (1k N=50)" out_1k.txt 50
    check_sorting       "Sorting check (1k N=50)" out_1k.txt
else
    echo -e "${RED}[FAIL] Crash (1k N=50)${NC}"
fi

echo -e "\n${YELLOW}[1k items] N=1 (full merge)${NC}"
time "$BIN" "$DATA_1K" 1 1 1 1 1 > out_1k_1.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (1k N=1)" out_1k_1.txt 1
    check_sorting       "Sorting check (1k N=1)" out_1k_1.txt
else
    echo -e "${RED}[FAIL] Crash (1k N=1)${NC}"
fi

echo -e "\n${YELLOW}[10k items] N=10000 (bez merge)${NC}"
time "$BIN" "$DATA_10K" 10000 1 1 1 1 > out_10k_full.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (10k full)" out_10k_full.txt 10000
    check_sorting       "Sorting check (10k full)" out_10k_full.txt
else
    echo -e "${RED}[FAIL] Crash (10k full)${NC}"
fi

echo -e "\n${YELLOW}[10k items] N=100 (partial)${NC}"
time "$BIN" "$DATA_10K" 100 1 1 1 1 > out_10k.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (10k N=100)" out_10k.txt 100
    check_sorting       "Sorting check (10k N=100)" out_10k.txt
else
    echo -e "${RED}[FAIL] Crash (10k N=100)${NC}"
fi

echo -e "\n${YELLOW}[10k items] N=1 (full merge)${NC}"
echo -e "${CYAN}Check speed (max ~10–15s)${NC}"
time "$BIN" "$DATA_10K" 1 1 1 1 1 > out_10k_1.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (10k N=1)" out_10k_1.txt 1
    check_sorting       "Sorting check (10k N=1)" out_10k_1.txt
else
    echo -e "${RED}[FAIL] Crash (10k N=1)${NC}"
fi

echo -e "\n${YELLOW}[100k items] N=100000 (bez merge)${NC}"
time "$BIN" "$DATA_100K" 100000 1 1 1 1 > out_100k_full.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100k full)" out_100k_full.txt 100000
    check_sorting       "Sorting check (100k full)" out_100k_full.txt
else
    echo -e "${RED}[FAIL] Crash (100k full)${NC}"
fi

echo -e "\n${YELLOW}[100k items] N=100 (partial)${NC}"
time "$BIN" "$DATA_100K" 100 1 1 1 1 > out_100k.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100k N=100)" out_100k.txt 100
    check_sorting       "Sorting check (100k N=100)" out_100k.txt
else
    echo -e "${RED}[FAIL] Crash (100k N=100)${NC}"
fi

echo -e "\n${YELLOW}[100k items] N=1 (full merge)${NC}"
echo -e "${CYAN}Tohle může být pomalejší, sleduj čas.${NC}"
time "$BIN" "$DATA_100K" 1 1 1 1 1 > out_100k_1.txt
if [ $? -eq 0 ]; then
    check_cluster_count "Count check (100k N=1)" out_100k_1.txt 1
    check_sorting       "Sorting check (100k N=1)" out_100k_1.txt
else
    echo -e "${RED}[FAIL] Crash (100k N=1)${NC}"
fi

# ------------------------------------------------------------
# Úklid dočasných souborů (velké výstupy nechávám)
# ------------------------------------------------------------
rm -f "$TMPIN" "$TMPOUT" "$TMPEX"
rm -f "$DATA_100" "$DATA_1K" "$DATA_10K" "$DATA_100K"

echo -e "\n${BLUE}=== TESTOVÁNÍ DOKONČENO ===${NC}"
