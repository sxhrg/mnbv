/**
 * netlist_parser.c - SPICE netlist parser
 *
 * Parses SPICE-format netlists and builds circuit objects.
 * Supports standard SPICE syntax and component models.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include "../include/hala_circuit.h"

#define MAX_LINE_LEN 1024
#define MAX_TOKENS 32

/* Parse engineering notation (1k, 1M, 1u, etc.) */
double hala_parse_value(const char* str) {
    char* endptr;
    double value = strtod(str, &endptr);

    if (*endptr != '\0') {
        char suffix = tolower(*endptr);
        switch (suffix) {
            case 'f': value *= 1e-15; break;
            case 'p': value *= 1e-12; break;
            case 'n': value *= 1e-9; break;
            case 'u': value *= 1e-6; break;
            case 'm': value *= 1e-3; break;
            case 'k': value *= 1e3; break;
            case 'x': value *= 1e6; break;  /* Meg */
            case 'g': value *= 1e9; break;
            case 't': value *= 1e12; break;
            default: break;
        }
    }

    return value;
}

/* Tokenize line */
int hala_tokenize(char* line, char** tokens, int max_tokens) {
    int n = 0;
    char* token = strtok(line, " \t\n\r");

    while (token != NULL && n < max_tokens) {
        tokens[n++] = token;
        token = strtok(NULL, " \t\n\r");
    }

    return n;
}

/* Parse node name to integer */
int hala_parse_node(const char* name) {
    if (strcmp(name, "0") == 0 || strcasecmp(name, "gnd") == 0) {
        return 0;  /* Ground */
    }
    return atoi(name);
}

/* Parse single netlist line */
int hala_parse_line(HalaCircuit* circuit, char* line) {
    if (!circuit || !line) return -1;

    /* Skip empty lines and comments */
    while (isspace(*line)) line++;
    if (*line == '\0' || *line == '*' || *line == '#') return 0;

    char* tokens[MAX_TOKENS];
    int n_tokens = hala_tokenize(line, tokens, MAX_TOKENS);

    if (n_tokens < 1) return 0;

    char type = toupper(tokens[0][0]);

    switch (type) {
        case 'R': {  /* Resistor: R1 n1 n2 value */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);
            double R = hala_parse_value(tokens[3]);
            return hala_circuit_add_resistor(circuit, n1, n2, R);
        }

        case 'C': {  /* Capacitor: C1 n1 n2 value */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);
            double C = hala_parse_value(tokens[3]);
            return hala_circuit_add_capacitor(circuit, n1, n2, C);
        }

        case 'L': {  /* Inductor: L1 n1 n2 value */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);
            double L = hala_parse_value(tokens[3]);
            return hala_circuit_add_inductor(circuit, n1, n2, L);
        }

        case 'V': {  /* Voltage source: V1 n+ n- DC value */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);

            /* Parse value (may have DC keyword) */
            double V = 0.0;
            if (n_tokens >= 5 && strcasecmp(tokens[3], "DC") == 0) {
                V = hala_parse_value(tokens[4]);
            } else {
                V = hala_parse_value(tokens[3]);
            }

            return hala_circuit_add_vsource(circuit, n1, n2, V);
        }

        case 'I': {  /* Current source: I1 n+ n- DC value */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);

            double I = 0.0;
            if (n_tokens >= 5 && strcasecmp(tokens[3], "DC") == 0) {
                I = hala_parse_value(tokens[4]);
            } else {
                I = hala_parse_value(tokens[3]);
            }

            return hala_circuit_add_isource(circuit, n1, n2, I);
        }

        case 'D': {  /* Diode: D1 n+ n- model */
            if (n_tokens < 4) return -1;
            int n1 = hala_parse_node(tokens[1]);
            int n2 = hala_parse_node(tokens[2]);

            /* Default diode parameters */
            double Is = 1e-14;
            double Vt = 0.026;

            return hala_circuit_add_diode(circuit, n1, n2, Is, Vt);
        }

        case '.': {  /* Control statement */
            if (strcasecmp(tokens[0], ".end") == 0) {
                return 1;  /* End of netlist */
            }
            /* Ignore other control statements for now */
            return 0;
        }

        default:
            /* Unknown component type */
            return 0;
    }
}

/* Parse netlist from file */
HalaCircuit* hala_netlist_parse_file(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (!fp) return NULL;

    HalaCircuit* circuit = hala_circuit_create(100, 100);
    if (!circuit) {
        fclose(fp);
        return NULL;
    }

    char line[MAX_LINE_LEN];
    int line_num = 0;

    while (fgets(line, sizeof(line), fp)) {
        line_num++;

        int result = hala_parse_line(circuit, line);
        if (result < 0) {
            fprintf(stderr, "Parse error at line %d: %s\n", line_num, line);
        } else if (result > 0) {
            break;  /* End of netlist */
        }
    }

    fclose(fp);
    return circuit;
}

/* Parse netlist from string */
HalaCircuit* hala_netlist_parse_string(const char* netlist) {
    if (!netlist) return NULL;

    HalaCircuit* circuit = hala_circuit_create(100, 100);
    if (!circuit) return NULL;

    char* netlist_copy = strdup(netlist);
    if (!netlist_copy) {
        hala_circuit_destroy(circuit);
        return NULL;
    }

    char* line = strtok(netlist_copy, "\n");
    while (line != NULL) {
        int result = hala_parse_line(circuit, line);
        if (result > 0) break;  /* End of netlist */

        line = strtok(NULL, "\n");
    }

    free(netlist_copy);
    return circuit;
}

/* Export circuit to SPICE netlist */
int hala_netlist_export(HalaCircuit* circuit, const char* filename) {
    if (!circuit || !filename) return -1;

    FILE* fp = fopen(filename, "w");
    if (!fp) return -1;

    fprintf(fp, "* HaLa Circuit Export\n");
    fprintf(fp, "* Generated netlist\n\n");

    for (int i = 0; i < circuit->num_components; i++) {
        HalaComponent* comp = &circuit->components[i];

        switch (comp->type) {
            case HALA_COMP_RESISTOR:
                fprintf(fp, "R%d %d %d %.6e\n", i+1, comp->node_pos, comp->node_neg, comp->value);
                break;

            case HALA_COMP_CAPACITOR:
                fprintf(fp, "C%d %d %d %.6e\n", i+1, comp->node_pos, comp->node_neg, comp->value);
                break;

            case HALA_COMP_INDUCTOR:
                fprintf(fp, "L%d %d %d %.6e\n", i+1, comp->node_pos, comp->node_neg, comp->value);
                break;

            case HALA_COMP_VSOURCE:
                fprintf(fp, "V%d %d %d DC %.6e\n", i+1, comp->node_pos, comp->node_neg, comp->value);
                break;

            case HALA_COMP_ISOURCE:
                fprintf(fp, "I%d %d %d DC %.6e\n", i+1, comp->node_pos, comp->node_neg, comp->value);
                break;

            case HALA_COMP_DIODE:
                fprintf(fp, "D%d %d %d DMOD\n", i+1, comp->node_pos, comp->node_neg);
                break;

            default:
                break;
        }
    }

    fprintf(fp, "\n.end\n");
    fclose(fp);

    return 0;
}
