#!/bin/bash

# ========================================
# Analizador de Memoria Worker - Page Faults y Reemplazos
# ========================================
# Analiza los logs del worker para resumir:
# - Page Faults (misses)
# - Page Hits
# - Reemplazos de páginas
# - Decisiones del algoritmo (CLOCK-M o LRU)

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Detectar si estamos en terminal o redirigiendo a archivo
if [ -t 1 ]; then
    # Terminal - usar colores
    COLOR_RESET="\033[0m"
    COLOR_BOLD="\033[1m"
    COLOR_RED="\033[0;31m"
    COLOR_GREEN="\033[0;32m"
    COLOR_YELLOW="\033[0;33m"
    COLOR_BLUE="\033[0;34m"
    COLOR_CYAN="\033[0;36m"
    COLOR_MAGENTA="\033[0;35m"
else
    # Archivo - sin colores
    COLOR_RESET=""
    COLOR_BOLD=""
    COLOR_RED=""
    COLOR_GREEN=""
    COLOR_YELLOW=""
    COLOR_BLUE=""
    COLOR_CYAN=""
    COLOR_MAGENTA=""
fi

print_header() {
    echo -e "${COLOR_BOLD}========================================${COLOR_RESET}"
    echo -e "${COLOR_BOLD}$1${COLOR_RESET}"
    echo -e "${COLOR_BOLD}========================================${COLOR_RESET}"
}

print_section() {
    echo ""
    echo -e "${COLOR_CYAN}$1${COLOR_RESET}"
    echo "----------------------------------------"
}

print_info() {
    echo -e "${COLOR_GREEN}[INFO]${COLOR_RESET} $1"
}

print_warning() {
    echo -e "${COLOR_YELLOW}[!]${COLOR_RESET} $1"
}

print_error() {
    echo -e "${COLOR_RED}[X]${COLOR_RESET} $1"
}

print_stat() {
    echo -e "${COLOR_BLUE}  ->${COLOR_RESET} $1"
}

analyze_log_section() {
    local log_file="$1"
    local query_name="$2"
    local start_line="$3"
    local end_line="$4"

    print_header "ANÁLISIS DE MEMORIA - $query_name"

    # Crear archivo temporal con la sección específica
    local temp_log="/tmp/worker_section_$$.log"
    if [ -n "$end_line" ]; then
        sed -n "${start_line},${end_line}p" "$log_file" > "$temp_log"
    else
        sed -n "${start_line},\$p" "$log_file" > "$temp_log"
    fi

    # Detectar algoritmo de reemplazo en esta sección
    local algorithm=$(grep -m1 "Algoritmo de reemplazo:" "$temp_log" | awk -F': ' '{print $2}')
    if [ -z "$algorithm" ]; then
        # Buscar en los logs de reemplazo
        if grep -q "CLOCK-M" "$temp_log"; then
            algorithm="CLOCK-M"
        elif grep -q "LRU" "$temp_log"; then
            algorithm="LRU"
        else
            algorithm="DESCONOCIDO"
        fi
    fi

    print_info "Algoritmo de reemplazo: ${COLOR_BOLD}$algorithm${COLOR_RESET}"

    # Detectar configuración de memoria
    local tam_memoria=$(grep -m1 "Tamaño de memoria:" "$temp_log" | awk '{print $4, $5}')
    if [ -n "$tam_memoria" ]; then
        print_info "Tamaño de memoria: $tam_memoria"
    fi

    local block_size=$(grep -m1 "Block size:" "$temp_log" | awk '{print $10}')
    if [ -n "$block_size" ]; then
        print_info "Tamaño de página (block): $block_size bytes"
    fi

    # Detectar query ejecutada
    local query_file=$(grep -m1 "Se recibe la Query. El path de operaciones es:" "$temp_log" | sed -n 's/.*es: \(.*\)/\1/p')
    if [ -n "$query_file" ]; then
        print_info "Query ejecutada: ${COLOR_BOLD}$query_file${COLOR_RESET}"
    fi

    echo ""

    # ========================================
    # SECCIÓN 1: Contadores generales
    # ========================================
    print_section "1. ESTADÍSTICAS GENERALES"

    local total_misses=$(grep -c "Memoria Miss" "$temp_log")
    local total_hits=$(grep -c "Memoria Hit" "$temp_log")
    local total_adds=$(grep -c "Memoria Add" "$temp_log")
    local total_replacements=$(grep -c "Se reemplaza la página" "$temp_log")
    local total_accesses=$((total_misses + total_hits))

    print_stat "Total de accesos a memoria: ${COLOR_BOLD}$total_accesses${COLOR_RESET}"
    print_stat "Page Faults (Misses): ${COLOR_RED}$total_misses${COLOR_RESET}"
    print_stat "Page Hits: ${COLOR_GREEN}$total_hits${COLOR_RESET}"
    print_stat "Páginas cargadas: ${COLOR_BLUE}$total_adds${COLOR_RESET}"
    print_stat "Reemplazos ejecutados: ${COLOR_YELLOW}$total_replacements${COLOR_RESET}"

    if [ $total_accesses -gt 0 ]; then
        local hit_rate=$(awk "BEGIN {printf \"%.2f\", ($total_hits / $total_accesses) * 100}")
        local miss_rate=$(awk "BEGIN {printf \"%.2f\", ($total_misses / $total_accesses) * 100}")
        print_stat "Hit Rate: ${COLOR_GREEN}${hit_rate}%${COLOR_RESET}"
        print_stat "Miss Rate: ${COLOR_RED}${miss_rate}%${COLOR_RESET}"
    fi

    # ========================================
    # SECCIÓN 2: Historial Cronológico de Accesos a Memoria
    # ========================================
    print_section "2. HISTORIAL CRONOLÓGICO DE ACCESOS"

    # Obtener todas las líneas de miss y hit con números de línea
    local access_num=1

    # Combinar misses y hits ordenados por línea
    while IFS=':' read -r line_num content; do
        if echo "$content" | grep -q "Memoria Miss"; then
            # Es un PAGE FAULT
            local file=$(echo "$content" | sed -n 's/.*File: \([^ ]*\).*/\1/p')
            local tag=$(echo "$content" | sed -n 's/.*Tag: \([^ ]*\).*/\1/p')
            local page=$(echo "$content" | sed -n 's/.*Pagina: \([0-9]*\).*/\1/p')

            echo ""
            echo -e "${COLOR_RED}╔════════════════════════════════════════════════════════════════╗${COLOR_RESET}"
            echo -e "${COLOR_RED}║ ${COLOR_BOLD}ACCESO #$access_num - PAGE FAULT${COLOR_RESET}${COLOR_RED}                                    ║${COLOR_RESET}"
            echo -e "${COLOR_RED}╚════════════════════════════════════════════════════════════════╝${COLOR_RESET}"
            echo -e "  ${COLOR_MAGENTA}[MISS]${COLOR_RESET} Página solicitada: ${COLOR_BOLD}$file:$tag/Pág:$page${COLOR_RESET}"

            # Buscar si hay un reemplazo asociado (buscar hacia adelante)
            local replacement_line=$(awk -v start=$line_num -v end=$((line_num + 100)) \
                'NR>=start && NR<=end && /Se reemplaza la página.*'"$file:$tag\/$page"'/{print NR; exit}' "$temp_log")

            if [ -n "$replacement_line" ]; then
                # Hubo reemplazo
                local replacement_text=$(sed -n "${replacement_line}p" "$temp_log")
                local victim=$(echo "$replacement_text" | sed -n 's/.*Se reemplaza la página \([^ ]*\) por.*/\1/p')

                echo ""
                echo -e "  ${COLOR_YELLOW}▶ RESOLUCIÓN: REEMPLAZO DE PÁGINA${COLOR_RESET}"
                echo -e "    Víctima seleccionada: ${COLOR_RED}$victim${COLOR_RESET}"
                echo -e "    Nueva página cargada: ${COLOR_GREEN}$file:$tag/Pág:$page${COLOR_RESET}"

                # Buscar marco asignado
                local marco_line=$(awk -v start=$replacement_line -v end=$((replacement_line + 50)) \
                    'NR>=start && NR<=end && /Se asigna el Marco:.*Página: '"$page"'.*File: '"$file"'.*Tag: '"$tag"'/{print; exit}' "$temp_log")

                if [ -n "$marco_line" ]; then
                    local marco=$(echo "$marco_line" | sed -n 's/.*Marco: \([0-9]*\).*/\1/p')
                    echo -e "    Marco asignado: ${COLOR_CYAN}$marco${COLOR_RESET}"
                fi

                # Buscar estado ANTES del reemplazo
                local before_state=$(awk -v start=$((replacement_line - 50)) -v end=$replacement_line \
                    'NR>=start && NR<end && /ESTADO DE PÁGINAS ANTES DE (CLOCK-M|LRU)/{flag=1} \
                     flag && /===/{if(seen) exit; seen=1; next} \
                     flag && /Marco [0-9]:/{print "      " $0}' "$temp_log")

                if [ -n "$before_state" ]; then
                    echo ""
                    echo -e "  ${COLOR_CYAN}[Estado ANTES del reemplazo]${COLOR_RESET}"
                    echo "$before_state"
                fi

                # Buscar detalles de la decisión del algoritmo
                echo ""
                echo -e "  ${COLOR_MAGENTA}[Decisión del algoritmo $algorithm]${COLOR_RESET}"

                if [ "$algorithm" = "CLOCK-M" ]; then
                    local clock_details=$(awk -v start=$((replacement_line - 30)) -v end=$((replacement_line + 5)) \
                        'NR>=start && NR<=end && /\[CLOCK-M\]/{print "      " $0}' "$temp_log")

                    if [ -n "$clock_details" ]; then
                        echo "$clock_details"
                    else
                        echo "      (No se encontraron detalles del algoritmo)"
                    fi
                elif [ "$algorithm" = "LRU" ]; then
                    # Para LRU, buscar tanto [LRU] como mensajes relacionados con timestamps
                    local lru_details=$(awk -v start=$((replacement_line - 50)) -v end=$((replacement_line + 10)) \
                        'NR>=start && NR<=end && (/\[LRU\]/ || /timestamp/ || /menos reciente/ || /LRU:/)' "$temp_log")

                    if [ -n "$lru_details" ]; then
                        echo "$lru_details" | sed 's/^/      /'
                    else
                        # Si no hay detalles explícitos, mostrar que LRU eligió la víctima
                        echo "      LRU seleccionó la página menos recientemente usada: $victim"
                    fi
                fi

                # Buscar estado DESPUÉS del reemplazo (puede estar ANTES del mensaje de reemplazo)
                local after_state=$(awk -v start=$((replacement_line - 20)) -v end=$((replacement_line + 60)) '
                    NR>=start && NR<=end {
                        if (/=== ESTADO DE PÁGINAS DESPUÉS DE (CLOCK-M|LRU) ===/) {
                            flag=1
                            next
                        }
                        if (flag && /===/) {
                            exit
                        }
                        if (flag && /Marco [0-9]:/) {
                            print "      " $0
                        }
                    }' "$temp_log")

                # Buscar estado FINAL (después de cargar la nueva página)
                local final_state=$(awk -v start=$replacement_line -v end=$((replacement_line + 100)) '
                    NR>=start && NR<=end {
                        if (/=== ESTADO FINAL DE LA MEMORIA ===/) {
                            flag=1
                            next
                        }
                        if (flag && /===/) {
                            exit
                        }
                        if (flag && /Marco [0-9]:/) {
                            print "      " $0
                        }
                    }' "$temp_log")

                if [ -n "$after_state" ]; then
                    echo ""
                    echo -e "  ${COLOR_CYAN}[Estado DESPUÉS de elegir víctima]${COLOR_RESET}"
                    echo "$after_state"
                fi

                if [ -n "$final_state" ]; then
                    echo ""
                    echo -e "  ${COLOR_GREEN}[Estado FINAL - Reemplazo completado]${COLOR_RESET}"
                    echo "$final_state"
                fi            else
                # No hubo reemplazo, asignación directa a marco libre
                echo ""
                echo -e "  ${COLOR_GREEN}▶ RESOLUCIÓN: ASIGNACIÓN DIRECTA (Marco libre disponible)${COLOR_RESET}"

                # Buscar marco asignado
                local marco_line=$(awk -v start=$line_num -v end=$((line_num + 100)) \
                    'NR>=start && NR<=end && /Se asigna el Marco:.*Página: '"$page"'.*File: '"$file"'.*Tag: '"$tag"'/{print; exit}' "$temp_log")

                if [ -n "$marco_line" ]; then
                    local marco=$(echo "$marco_line" | sed -n 's/.*Marco: \([0-9]*\).*/\1/p')
                    echo -e "    Marco asignado: ${COLOR_CYAN}$marco${COLOR_RESET}"
                    echo -e "    Página cargada: ${COLOR_GREEN}$file:$tag/Pág:$page${COLOR_RESET}"
                fi

                # Buscar estado DESPUÉS de la asignación
                local after_state=$(awk -v start=$line_num -v end=$((line_num + 80)) \
                    'NR>=start && NR<end && /ESTADO DE PÁGINAS DESPUÉS DE ESCRIBIR/{flag=1} \
                     flag && /===/{if(seen) exit; seen=1; next} \
                     flag && /Marco [0-9]:/{print "      " $0}' "$temp_log")

                if [ -n "$after_state" ]; then
                    echo ""
                    echo -e "  ${COLOR_CYAN}[Estado DESPUÉS de la asignación]${COLOR_RESET}"
                    echo "$after_state"
                fi
            fi

        elif echo "$content" | grep -q "Memoria Hit"; then
            # Es un HIT
            local file=$(echo "$content" | sed -n 's/.*File: \([^ ]*\).*/\1/p')
            local tag=$(echo "$content" | sed -n 's/.*Tag: \([^ ]*\).*/\1/p')
            local page=$(echo "$content" | sed -n 's/.*Pagina: \([0-9]*\).*/\1/p')

            echo ""
            echo -e "${COLOR_GREEN}╔════════════════════════════════════════════════════════════════╗${COLOR_RESET}"
            echo -e "${COLOR_GREEN}║ ${COLOR_BOLD}ACCESO #$access_num - PAGE HIT${COLOR_RESET}${COLOR_GREEN}                                      ║${COLOR_RESET}"
            echo -e "${COLOR_GREEN}╚════════════════════════════════════════════════════════════════╝${COLOR_RESET}"
            echo -e "  ${COLOR_GREEN}[HIT]${COLOR_RESET} Página encontrada en memoria: ${COLOR_BOLD}$file:$tag/Pág:$page${COLOR_RESET}"
            echo -e "  ${COLOR_GREEN}▶ No se requiere carga desde Storage${COLOR_RESET}"
        fi

        access_num=$((access_num + 1))

    done < <(grep -n -E "Memoria (Miss|Hit)" "$temp_log")

    echo ""

    # ========================================
    # SECCIÓN 3: Resumen por archivo
    # ========================================
    print_section "3. RESUMEN POR ARCHIVO"

    # Obtener lista única de archivos accedidos
    local files=$(grep -E "Memoria (Miss|Hit)" "$temp_log" | \
                  sed -n 's/.*File: \([^ ]*\) - Tag: \([^ ]*\).*/\1:\2/p' | \
                  sort -u)

    for filetag in $files; do
        local file=$(echo "$filetag" | cut -d: -f1)
        local tag=$(echo "$filetag" | cut -d: -f2)

        local file_misses=$(grep "Memoria Miss" "$temp_log" | grep -c "File: $file - Tag: $tag")
        local file_hits=$(grep "Memoria Hit" "$temp_log" | grep -c "File: $file - Tag: $tag")
        local file_accesses=$((file_misses + file_hits))

        echo -e "  ${COLOR_BOLD}$file:$tag${COLOR_RESET}"
        print_stat "Accesos: $file_accesses (Misses: ${COLOR_RED}$file_misses${COLOR_RESET}, Hits: ${COLOR_GREEN}$file_hits${COLOR_RESET})"
    done

    echo ""
    print_header "FIN DEL ANÁLISIS - $query_name"
    echo ""

    # Limpiar archivo temporal
    rm -f "$temp_log"
}

analyze_full_log() {
    local log_file="$1"

    if [ ! -f "$log_file" ]; then
        print_error "Log no encontrado: $log_file"
        return 1
    fi

    # Detectar puntos de inicio de cada ejecución
    # Buscar líneas que indiquen reinicio del worker
    local query_starts=($(grep -n "Se recibe la Query. El path de operaciones es:" "$log_file" | cut -d: -f1))

    local num_queries=${#query_starts[@]}

    if [ $num_queries -eq 0 ]; then
        print_error "No se encontraron queries en el log"
        return 1
    fi

    print_info "Se detectaron $num_queries queries en el log"
    echo ""

    # Analizar cada query
    for i in "${!query_starts[@]}"; do
        local start_line=${query_starts[$i]}
        local end_line=""

        # Determinar línea final (inicio de la siguiente query o fin del archivo)
        if [ $((i + 1)) -lt $num_queries ]; then
            end_line=$((${query_starts[$((i + 1))]} - 1))
        fi

        # Extraer nombre de la query
        local query_path=$(sed -n "${start_line}p" "$log_file" | sed -n 's/.*es: \(.*\)/\1/p')
        local query_name=$(basename "$query_path")

        # Determinar algoritmo aproximado por el nombre de la query
        local algo_hint=""
        if echo "$query_name" | grep -qi "MEMORIA_WORKER_2"; then
            algo_hint=" (Probablemente LRU)"
        elif echo "$query_name" | grep -qi "MEMORIA_WORKER"; then
            algo_hint=" (Probablemente CLOCK-M)"
        fi

        analyze_log_section "$log_file" "Query $((i + 1)): $query_name$algo_hint" "$start_line" "$end_line"

        # Separador entre queries
        if [ $((i + 1)) -lt $num_queries ]; then
            echo ""
            echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
            echo ""
        fi
    done
}

# ========================================
# MAIN
# ========================================

if [ $# -eq 0 ]; then
    echo "Uso: $0 <archivo_log>"
    echo ""
    echo "El script detecta automáticamente todas las queries en el log"
    echo "y analiza cada una por separado (CLOCK-M, LRU, etc.)"
    echo ""
    echo "Ejemplos:"
    echo "  $0 worker_1.log"
    echo "  $0 worker/logs/worker_1.log"
    echo ""
    echo "Para guardar en archivo:"
    echo "  $0 worker_1.log > analisis_completo.txt"
    exit 1
fi

LOG_FILE="$1"

analyze_full_log "$LOG_FILE"
