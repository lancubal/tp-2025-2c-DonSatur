#!/bin/bash

# ========================================
# Analizador de Planificación con Aging
# ========================================
# Analiza logs de Master para mostrar cronológicamente:
# - Llegada de queries y sus prioridades iniciales
# - Eventos de aging (aumento de prioridad)
# - Desalojos de queries en ejecución
# - Asignaciones de queries a workers

# Detectar si la salida es un terminal para colores
if [ -t 1 ]; then
    COLOR_RESET='\033[0m'
    COLOR_BOLD='\033[1m'
    COLOR_RED='\033[0;31m'
    COLOR_GREEN='\033[0;32m'
    COLOR_YELLOW='\033[0;33m'
    COLOR_BLUE='\033[0;34m'
    COLOR_MAGENTA='\033[0;35m'
    COLOR_CYAN='\033[0;36m'
    COLOR_WHITE='\033[1;37m'
    BOLD_RED='\033[1;31m'
    BOLD_GREEN='\033[1;32m'
    BOLD_YELLOW='\033[1;33m'
    BOLD_BLUE='\033[1;34m'
    BOLD_MAGENTA='\033[1;35m'
    BOLD_CYAN='\033[1;36m'
else
    COLOR_RESET=''
    COLOR_BOLD=''
    COLOR_RED=''
    COLOR_GREEN=''
    COLOR_YELLOW=''
    COLOR_BLUE=''
    COLOR_MAGENTA=''
    COLOR_CYAN=''
    COLOR_WHITE=''
    BOLD_RED=''
    BOLD_GREEN=''
    BOLD_YELLOW=''
    BOLD_BLUE=''
    BOLD_MAGENTA=''
    BOLD_CYAN=''
fi

# Función para imprimir header
print_header() {
    echo -e "${COLOR_BOLD}======================================================================${COLOR_RESET}"
    echo -e "${BOLD_CYAN}   ANÁLISIS DE PLANIFICACIÓN CON PRIORIDADES Y AGING${COLOR_RESET}"
    echo -e "${COLOR_BOLD}======================================================================${COLOR_RESET}"
    echo ""
}

# Función para imprimir separador de sección
print_section() {
    echo ""
    echo -e "${COLOR_BOLD}----------------------------------------------------------------------${COLOR_RESET}"
    echo -e "${BOLD_YELLOW}$1${COLOR_RESET}"
    echo -e "${COLOR_BOLD}----------------------------------------------------------------------${COLOR_RESET}"
}

# Función para formatear timestamp
format_time() {
    local timestamp="$1"
    echo "$timestamp" | awk -F'[: ]' '{print $2":"$3":"$4":"$5}'
}

# Función principal de análisis
analyze_aging_log() {
    local logfile="$1"

    if [ ! -f "$logfile" ]; then
        echo -e "${COLOR_RED}ERROR: No se encuentra el archivo de log: $logfile${COLOR_RESET}"
        exit 1
    fi

    # Extraer solo la sección de PRIORIDADES (segunda parte del log)
    local temp_file=$(mktemp)
    awk '/Algoritmo de planificación: PRIORIDADES/,0' "$logfile" > "$temp_file"

    # Variables para rastrear estado
    declare -A query_names
    declare -A query_priorities
    declare -A query_states
    declare -A worker_states

    print_header

    # Detectar configuración del sistema
    echo -e "${COLOR_CYAN}[*] Configuración del Sistema${COLOR_RESET}"
    echo -e "${COLOR_BOLD}----------------------------------------------------------------------${COLOR_RESET}"

    local algorithm=$(grep -m1 "Algoritmo de planificación:" "$temp_file" | awk '{print $NF}')
    local aging_time=$(grep -m1 "Tiempo aging:" "$temp_file" | awk '{print $(NF-1), $NF}')

    echo -e "  Algoritmo de Planificación: ${BOLD_GREEN}$algorithm${COLOR_RESET}"
    echo -e "  Tiempo de Aging:            ${BOLD_GREEN}$aging_time${COLOR_RESET}"
    echo ""

    # Contar workers
    local worker_count=$(grep -c "Se conecta el Worker" "$temp_file")
    echo -e "  Workers Conectados:         ${BOLD_GREEN}$worker_count${COLOR_RESET}"

    # Listar workers
    grep "Se conecta el Worker" "$temp_file" | while read -r line; do
        local worker_id=$(echo "$line" | grep -oP 'Worker \K\d+')
        local timestamp=$(echo "$line" | grep -oP '^\[.*?\] \K\d+:\d+:\d+:\d+')
        echo -e "    - Worker ${BOLD_CYAN}$worker_id${COLOR_RESET} conectado a las $timestamp"
    done

    print_section "CRONOLOGÍA DE EVENTOS"

    # Crear archivo temporal con todos los eventos relevantes
    local events_file=$(mktemp)

    # Extraer eventos con timestamps usando sed en lugar de grep para evitar problemas con ->
    while IFS= read -r line; do
        timestamp=$(echo "$line" | awk '{print $2}')

        # Query llegando
        if echo "$line" | grep -q "Se conecta un Query Control"; then
            query_file=$(echo "$line" | sed -n 's/.*Query \([^ ]*\) con prioridad.*/\1/p')
            query_id=$(echo "$line" | sed -n 's/.*Id asignado: \([0-9]*\).*/\1/p')
            priority=$(echo "$line" | sed -n 's/.*prioridad \([0-9]*\) .*/\1/p')
            nivel_mp=$(echo "$line" | sed -n 's/.*Nivel multiprocesamiento \([0-9]*\).*/\1/p')
            echo "$timestamp|QUERY_ARRIVED|$query_id|$priority|$query_file|$nivel_mp" >> "$events_file"
        fi

        # Query enviada a worker
        if echo "$line" | grep -q "Se envía la Query"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\) al.*/\1/p')
            worker_id=$(echo "$line" | sed -n 's/.*Worker \([0-9]*\).*/\1/p')
            echo "$timestamp|QUERY_ASSIGNED|$query_id|$worker_id" >> "$events_file"
        fi

        # Query marcada para desalojo
        if echo "$line" | grep -q "marcada para desalojo"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\) marcada.*/\1/p')
            worker_id=$(echo "$line" | sed -n 's/.*Worker \([0-9]*\).*/\1/p')
            echo "$timestamp|QUERY_EVICTION_START|$query_id|$worker_id" >> "$events_file"
        fi

        # Desalojo completado - solo capturar el mensaje INFO con datos completos
        if echo "$line" | grep -q "## Worker.*completó desalojo de Query"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\).*/\1/p')
            worker_id=$(echo "$line" | sed -n 's/.*Worker \([0-9]*\).*/\1/p')
            pc=$(echo "$line" | sed -n 's/.*PC \([0-9]*\).*/\1/p')
            echo "$timestamp|QUERY_EVICTION_DONE|$query_id|$worker_id|$pc" >> "$events_file"
        fi

        # Cambio de estado
        if echo "$line" | grep -q "cambió de estado"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\) cambió.*/\1/p')
            # Extraer estados con sed para manejar bien el ->
            old_state=$(echo "$line" | sed -n 's/.*estado: \([A-Z]*\) .*/\1/p')
            new_state=$(echo "$line" | sed -n 's/.* -> \([A-Z]*\).*/\1/p')
            echo "$timestamp|STATE_CHANGE|$query_id|$old_state|$new_state" >> "$events_file"
        fi

        # Detección de aging: "Mejor query en READY: Query X (prioridad Y)"
        # Esto indica que el hilo de aging está evaluando queries
        if echo "$line" | grep -q "\[AGING\] Mejor query en READY"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\).*/\1/p')
            priority=$(echo "$line" | sed -n 's/.*prioridad \([0-9]*\).*/\1/p')
            echo "$timestamp|AGING_EVAL|$query_id|$priority" >> "$events_file"
        fi

        # Desalojo por aging detectado
        if echo "$line" | grep -q "\[AGING\] Planificador desalojando"; then
            query_id=$(echo "$line" | sed -n 's/.*Query \([0-9]*\).*/\1/p')
            priority=$(echo "$line" | sed -n 's/.*prioridad \([0-9]*\).*/\1/p')
            echo "$timestamp|AGING_CAUSED_EVICTION|$query_id|$priority" >> "$events_file"
        fi

        # Cambio de prioridad por aging: "##<id> Cambio de prioridad: <old> - <new>"
        if echo "$line" | grep -q "##.*Cambio de prioridad"; then
            query_id=$(echo "$line" | sed -n 's/.*##\([0-9]*\) Cambio.*/\1/p')
            old_priority=$(echo "$line" | sed -n 's/.*: \([0-9]*\) - .*/\1/p')
            new_priority=$(echo "$line" | sed -n 's/.* - \([0-9]*\).*/\1/p')
            echo "$timestamp|PRIORITY_CHANGED|$query_id|$old_priority|$new_priority" >> "$events_file"
        fi

    done < <(grep -E "(Se conecta un Query Control|Se envía la Query|## Worker.*completó desalojo de Query|marcada para desalojo|cambió de estado|\[AGING\] Mejor query en READY|\[AGING\] Planificador desalojando|##.*Cambio de prioridad)" "$temp_file")    # Procesar eventos cronológicamente
    local event_num=0
    sort "$events_file" | while IFS='|' read -r timestamp event_type param1 param2 param3 param4; do
        event_num=$((event_num + 1))

        case "$event_type" in
            QUERY_ARRIVED)
                query_id="$param1"
                priority="$param2"
                query_file="$param3"
                nivel_mp="$param4"
                query_name=$(basename "$query_file")

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_GREEN}>>> QUERY LLEGÓ <<<${COLOR_RESET}"
                echo -e "  Query ID:            ${BOLD_WHITE}$query_id${COLOR_RESET}"
                echo -e "  Archivo:             ${COLOR_CYAN}$query_name${COLOR_RESET}"
                echo -e "  Prioridad Inicial:   ${BOLD_YELLOW}$priority${COLOR_RESET}"
                echo -e "  Nivel de Multiprog:  ${COLOR_MAGENTA}$nivel_mp${COLOR_RESET}"
                ;;

            QUERY_ASSIGNED)
                query_id="$param1"
                worker_id="$param2"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_GREEN}>>> QUERY ASIGNADA <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET} → Worker ${BOLD_CYAN}$worker_id${COLOR_RESET}"
                echo -e "  Estado: ${BOLD_GREEN}EJECUTANDO${COLOR_RESET}"
                ;;

            QUERY_EVICTION_START)
                query_id="$param1"
                worker_id="$param2"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_RED}>>> DESALOJO INICIADO <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET} en Worker ${BOLD_CYAN}$worker_id${COLOR_RESET} marcada para desalojo"
                echo -e "  Motivo: ${COLOR_RED}Query de mayor prioridad necesita el worker${COLOR_RESET}"
                ;;

            QUERY_EVICTION_DONE)
                query_id="$param1"
                worker_id="$param2"
                pc="$param3"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_YELLOW}>>> DESALOJO COMPLETADO <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET} desalojada del Worker ${BOLD_CYAN}$worker_id${COLOR_RESET}"
                echo -e "  PC guardado:         ${COLOR_YELLOW}$pc${COLOR_RESET}"
                echo -e "  Nuevo estado:        ${BOLD_YELLOW}READY (esperando reasignación)${COLOR_RESET}"
                ;;

            STATE_CHANGE)
                query_id="$param1"
                old_state="$param2"
                new_state="$param3"

                # Color según estado
                case "$new_state" in
                    READY) state_color="$BOLD_YELLOW" ;;
                    EXEC) state_color="$BOLD_GREEN" ;;
                    EXIT) state_color="$BOLD_MAGENTA" ;;
                    BLOCK) state_color="$BOLD_RED" ;;
                    *) state_color="$COLOR_WHITE" ;;
                esac

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${COLOR_BLUE}>>> CAMBIO DE ESTADO <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET}: ${COLOR_CYAN}$old_state${COLOR_RESET} → ${state_color}$new_state${COLOR_RESET}"
                ;;

            AGING_APPLIED)
                query_id="$param1"
                old_priority="$param2"
                new_priority="$param3"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_MAGENTA}>>> AGING APLICADO <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET} recibió boost de prioridad"
                echo -e "  Prioridad: ${COLOR_YELLOW}$old_priority${COLOR_RESET} → ${BOLD_YELLOW}$new_priority${COLOR_RESET}"
                ;;

            AGING_EVAL)
                query_id="$param1"
                priority="$param2"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${COLOR_MAGENTA}>>> AGING EVALUANDO <<<${COLOR_RESET}"
                echo -e "  Hilo de Aging detectó Query ${BOLD_WHITE}$query_id${COLOR_RESET} esperando en READY"
                echo -e "  Prioridad actual: ${BOLD_YELLOW}$priority${COLOR_RESET}"
                ;;

            PRIORITY_CHANGED)
                query_id="$param1"
                old_priority="$param2"
                new_priority="$param3"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_MAGENTA}>>> AGING: PRIORIDAD MEJORADA <<<${COLOR_RESET}"
                echo -e "  Query ${BOLD_WHITE}$query_id${COLOR_RESET} ganó prioridad por aging"
                echo -e "  Cambio: ${COLOR_YELLOW}$old_priority${COLOR_RESET} → ${BOLD_GREEN}$new_priority${COLOR_RESET}"
                ;;

            AGING_CAUSED_EVICTION)
                query_id="$param1"
                priority="$param2"

                echo ""
                echo -e "${BOLD_CYAN}[$timestamp]${COLOR_RESET} ${BOLD_MAGENTA}>>> AGING DESENCADENÓ DESALOJO <<<${COLOR_RESET}"
                echo -e "  ${BOLD_RED}¡El aging provocó que se desaloje Query $query_id!${COLOR_RESET}"
                echo -e "  Query desalojada tenía prioridad: ${COLOR_RED}$priority${COLOR_RESET}"
                echo -e "  Motivo: ${COLOR_GREEN}Una query en READY ahora tiene mayor prioridad${COLOR_RESET}"
                ;;
        esac
    done

    # Resumen final
    print_section "RESUMEN DE LA EJECUCIÓN"

    echo -e "${COLOR_CYAN}[*] Estadísticas de Queries${COLOR_RESET}"
    echo -e "${COLOR_BOLD}----------------------------------------------------------------------${COLOR_RESET}"

    local total_queries=$(grep -c "Se conecta un Query Control" "$temp_file")
    echo -e "  Total de Queries:           ${BOLD_WHITE}$total_queries${COLOR_RESET}"

    local completed_queries=$(grep -c "Se terminó la Query" "$temp_file")
    echo -e "  Queries Completadas:        ${BOLD_GREEN}$completed_queries${COLOR_RESET}"

    local evictions=$(grep -c "## Worker.*completó desalojo de Query" "$temp_file")
    echo -e "  Desalojos Totales:          ${BOLD_RED}$evictions${COLOR_RESET}"

    local priority_changes=$(grep -c "##.*Cambio de prioridad" "$temp_file" 2>/dev/null || echo "0")
    echo -e "  Cambios de Prioridad:       ${BOLD_MAGENTA}$priority_changes${COLOR_RESET}"

    local aging_eval=$(grep -c "\[AGING\] Mejor query en READY" "$temp_file" 2>/dev/null || echo "0")
    echo -e "  Evaluaciones de Aging:      ${COLOR_MAGENTA}$aging_eval${COLOR_RESET}"

    local aging_evictions=$(grep -c "\[AGING\] Planificador desalojando" "$temp_file" 2>/dev/null || echo "0")
    echo -e "  Desalojos por Aging:        ${BOLD_RED}$aging_evictions${COLOR_RESET}"    echo ""
    echo -e "${COLOR_BOLD}----------------------------------------------------------------------${COLOR_RESET}"

}
# Verificar argumentos
if [ $# -eq 0 ]; then
    echo "Uso: $0 <archivo_log>"
    echo ""
    echo "Ejemplo: $0 master.log"
    echo "         $0 master.log > analisis_aging.txt"
    exit 1
fi

# Ejecutar análisis
analyze_aging_log "$1"
