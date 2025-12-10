#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define RED     "\x1b[31m"
#define GREEN   "\x1b[32m"
#define YELLOW  "\x1b[33m"
#define BLUE    "\x1b[34m"
#define MAGENTA "\x1b[35m"
#define CYAN    "\x1b[36m"
#define CRESET   "\x1b[0m"

// Флаг для включения/выключения отладки
#define DEBUG_MODE 1

/**  Created by Vladyslav Doroshenko during the 1st semester at FIT VUT
 *   https://github.com/D0R1Sh
 */



typedef struct flow {
    double total_bytes;
    double flow_duration;
    double packet_count;
    double avg_interarrival_time;
    double avg_packet_len;
    int flow_id;
} flow;

typedef struct dist {
    int flow_id1;
    int flow_id2;
    double distance;
} dist;

typedef struct cluster {
    int* flows_idx_arr;
    int size;
} cluster;

typedef struct {
    int* parent;
    int* rank;
    int size;
    flow* flows_ref;  // Ссылка на flows для отладки
    int flows_count;
} UnionFind;

// ========== ФУНКЦИИ ОТЛАДКИ ==========

// ========== ДЕКЛАРАЦИИ ФУНКЦИЙ ==========
int uf_find(UnionFind* uf, int x);
bool uf_union(UnionFind* uf, int x, int y);
UnionFind* uf_init(flow* flows, int count, const int* max_id);
void uf_free(UnionFind* uf);
void debug_print_uf_state(UnionFind* uf, const char* message);
void debug_print_union(UnionFind* uf, int x, int y, int root_x, int root_y, bool success);


// Вывод состояния всех деревьев
void debug_print_uf_state(UnionFind* uf, const char* message) {
    if (!DEBUG_MODE) return;

    printf("\n" CYAN "========================================\n" CRESET);
    printf(CYAN "%s\n" CRESET, message);
    printf(CYAN "========================================\n" CRESET);

    // Собираем корни и их детей
    typedef struct {
        int root;
        int* children;
        int child_count;
        int capacity;
    } Tree;

    Tree* trees = calloc(uf->flows_count, sizeof(Tree));
    int tree_count = 0;

    // Находим все корни
    for (int i = 0; i < uf->flows_count; i++) {
        int fid = uf->flows_ref[i].flow_id;
        int root = uf_find(uf, fid);

        // Проверяем, есть ли уже дерево с этим корнем
        int tree_idx = -1;
        for (int j = 0; j < tree_count; j++) {
            if (trees[j].root == root) {
                tree_idx = j;
                break;
            }
        }

        // Создаем новое дерево
        if (tree_idx == -1) {
            tree_idx = tree_count++;
            trees[tree_idx].root = root;
            trees[tree_idx].children = malloc(sizeof(int) * uf->flows_count);
            trees[tree_idx].child_count = 0;
            trees[tree_idx].capacity = uf->flows_count;
        }

        // Добавляем flow_id в дерево
        trees[tree_idx].children[trees[tree_idx].child_count++] = fid;
    }

    printf(YELLOW "Total trees (clusters): %d\n\n" CRESET, tree_count);

    // Выводим каждое дерево
    for (int i = 0; i < tree_count; i++) {
        printf(GREEN "Tree %d (root: %d, size: %d):\n" CRESET,
               i + 1, trees[i].root, trees[i].child_count);

        // Визуализация дерева
        printf("  ");
        for (int j = 0; j < trees[i].child_count; j++) {
            int fid = trees[i].children[j];

            if (fid == trees[i].root) {
                printf(MAGENTA "[%d]" CRESET, fid);  // Корень выделяем
            } else {
                printf("%d", fid);
            }

            if (j < trees[i].child_count - 1) {
                printf(" -> ");
            }
        }
        printf("\n");

        // Показываем структуру parent
        printf("  Parent structure: ");
        for (int j = 0; j < trees[i].child_count; j++) {
            int fid = trees[i].children[j];
            printf("%d->%d ", fid, uf->parent[fid]);
        }
        printf("\n\n");

        free(trees[i].children);
    }

    free(trees);
    printf(CYAN "========================================\n\n" CRESET);
}

// Вывод конкретного объединения
void debug_print_union(UnionFind* uf, int x, int y, int root_x, int root_y, bool success) {
    if (!DEBUG_MODE) return;

    if (success) {
        printf(GREEN "✓ UNION: " CRESET "flow_id %d and %d ", x, y);
        printf("(roots: %d <- %d) ", root_x, root_y);
        printf(GREEN "[SUCCESS]\n" CRESET);
    } else {
        printf(YELLOW "○ UNION: " CRESET "flow_id %d and %d ", x, y);
        printf("(already in same tree with root %d) ", root_x);
        printf(YELLOW "[SKIPPED]\n" CRESET);
    }
}

// Вывод информации о дистанции
void debug_print_distance_info(dist* d, int index, int total) {
    if (!DEBUG_MODE) return;

    printf(BLUE "\n--- Distance #%d/%d ---\n" CRESET, index + 1, total);
    printf("  flow_id1: %d\n", d->flow_id1);
    printf("  flow_id2: %d\n", d->flow_id2);
    printf("  distance: %.6f\n", d->distance);
}

// ========== ОСНОВНЫЕ ФУНКЦИИ ==========

int uf_find(UnionFind* uf, int x) {
    if (uf->parent[x] != x) {
        uf->parent[x] = uf_find(uf, uf->parent[x]);
    }
    return uf->parent[x];
}

UnionFind* uf_init(flow* flows, int count, const int* max_id) {
    UnionFind* uf = malloc(sizeof(UnionFind));
    if (!uf) {
        fprintf(stderr, RED "[ERROR] Failed to allocate UnionFind\n" CRESET);
        return NULL;
    }

    uf->size = *max_id + 1;
    uf->flows_ref = flows;
    uf->flows_count = count;

    uf->parent = malloc(sizeof(int) * uf->size);
    if (!uf->parent) {
        fprintf(stderr, RED "[ERROR] Failed to allocate parent array\n" CRESET);
        free(uf);
        return NULL;
    }

    uf->rank = calloc(uf->size, sizeof(int));
    if (!uf->rank) {
        fprintf(stderr, RED "[ERROR] Failed to allocate rank array\n" CRESET);
        free(uf->parent);
        free(uf);
        return NULL;
    }

    for (int i = 0; i < uf->size; i++) {
        uf->parent[i] = -1;
    }

    for (int i = 0; i < count; i++) {
        int flow_id = flows[i].flow_id;
        uf->parent[flow_id] = flow_id;
    }

    if (DEBUG_MODE) {
        printf(CYAN "\n========================================\n" CRESET);
        printf(CYAN "INITIALIZATION COMPLETE\n" CRESET);
        printf(CYAN "========================================\n" CRESET);
        printf("Total flows: %d\n", count);
        printf("Max flow_id: %d\n", *max_id);
        printf("UnionFind array size: %d\n\n", uf->size);
    }

    debug_print_uf_state(uf, "Initial state: Each flow is its own tree");

    return uf;
}

bool uf_union(UnionFind* uf, int x, int y) {
    int x_root = uf_find(uf, x);
    int y_root = uf_find(uf, y);

    if (x_root == y_root) {
        debug_print_union(uf, x, y, x_root, y_root, false);
        return false;
    }

    if (uf->rank[x_root] < uf->rank[y_root]) {
        uf->parent[x_root] = y_root;
        debug_print_union(uf, x, y, y_root, x_root, true);
    } else if (uf->rank[x_root] > uf->rank[y_root]) {
        uf->parent[y_root] = x_root;
        debug_print_union(uf, x, y, x_root, y_root, true);
    } else {
        uf->parent[y_root] = x_root;
        uf->rank[x_root]++;
        debug_print_union(uf, x, y, x_root, y_root, true);
    }

    return true;
}

void uf_free(UnionFind* uf) {
    if (uf) {
        free(uf->parent);
        free(uf->rank);
        free(uf);
    }
}

int union_clustering(UnionFind* uf, dist* array, int target_clusters_num, int all_pairs) {
    int actual_clusters_num = uf->flows_count;

    if (DEBUG_MODE) {
        printf(CYAN "\n========================================\n" CRESET);
        printf(CYAN "STARTING HIERARCHICAL CLUSTERING\n" CRESET);
        printf(CYAN "========================================\n" CRESET);
        printf("Initial clusters: %d\n", actual_clusters_num);
        printf("Target clusters: %d\n", target_clusters_num);
        printf("Total distances to process: %d\n\n", all_pairs);
    }

    for (int i = 0; i < all_pairs && actual_clusters_num > target_clusters_num; i++) {
        debug_print_distance_info(&array[i], i, all_pairs);

        int flow_id1 = array[i].flow_id1;
        int flow_id2 = array[i].flow_id2;

        bool union_result = uf_union(uf, flow_id1, flow_id2);

        if (union_result) {
            actual_clusters_num--;

            if (DEBUG_MODE) {
                printf(YELLOW "  Clusters remaining: %d\n" CRESET, actual_clusters_num);

                // Показываем состояние после каждого объединения
                char msg[256];
                snprintf(msg, sizeof(msg), "State after merging %d and %d (clusters: %d)",
                         flow_id1, flow_id2, actual_clusters_num);
                debug_print_uf_state(uf, msg);
            }
        }

        if (actual_clusters_num == target_clusters_num) {
            printf(GREEN "\n✓ Target number of clusters reached!\n" CRESET);
            break;
        }
    }

    return actual_clusters_num;
}

dist* allocate_dist_arr(int count) {
    dist* dist_array = malloc(sizeof(dist) * count);
    if (!dist_array) {
        fprintf(stderr, RED "[ERROR] Failed to allocate dist array\n" CRESET);
        return NULL;
    }
    return dist_array;
}

int compare_ints(const void* a, const void* b) {
    return (*(int*)a - *(int*)b);
}

int compare_dist(const void* a, const void* b) {
    const dist* d1 = a;
    const dist* d2 = b;

    if (d1->distance < d2->distance) return -1;
    if (d1->distance > d2->distance) return 1;
    return 0;
}

bool check_ip(const int *array1, const int* array2) {
    for (int i = 0; i < 4; i++) {
        if (array1[i] < 0 || array1[i] > 255) {
            return false;
        }
        if (array2[i] < 0 || array2[i] > 255) {
            return false;
        }
    }
    return true;
}

void calculate_dist(const flow* flows, double WB, double WT, double WD, double WS, int count, dist* array) {
    int arr_counter = 0;

    for (int i = 0; i < count-1; i++) {
        double Bf = flows[i].total_bytes;
        double Tf = flows[i].flow_duration;
        double Df = flows[i].avg_interarrival_time;
        double Sf = flows[i].avg_packet_len;
        int id1 = flows[i].flow_id;

        for (int j = i + 1; j < count; j++) {
            double dB = Bf - flows[j].total_bytes;
            double dT = Tf - flows[j].flow_duration;
            double dD = Df - flows[j].avg_interarrival_time;
            double dS = Sf - flows[j].avg_packet_len;

            array[arr_counter].distance = WB * dB * dB + WT * dT * dT + WD * dD * dD + WS * dS * dS;
            array[arr_counter].flow_id1 = id1;
            array[arr_counter].flow_id2 = flows[j].flow_id;
            arr_counter++;
        }
    }
}

flow* read_file(const char* soubor, int* count, int* max_id) {
    FILE* fp = fopen(soubor, "r");
    if (fp == NULL) {
        fprintf(stderr, RED "[ERROR] Error opening file %s\n" CRESET, soubor);
        return NULL;
    }

    if (fscanf(fp, "count=%d", count) != 1 || *count <= 0) {
        fprintf(stderr, RED "[ERROR] Invalid first line (expected count = X)\n" CRESET);
        fclose(fp);
        return NULL;
    }

    flow* flows = malloc(sizeof(flow) * *count);
    if (flows == NULL) {
        fprintf(stderr, RED "[ERROR] Flows allocation failed\n" CRESET);
        fclose(fp);
        return NULL;
    }

    int matched = 0;
    int temp_ip_arr1[4];
    int temp_ip_arr2[4];

    for(int i = 0; i < *count; i++) {
        matched = fscanf(fp, "%i %i.%i.%i.%i %i.%i.%i.%i %lf %lf %lf %lf", &flows[i].flow_id,
             &temp_ip_arr1[0], &temp_ip_arr1[1], &temp_ip_arr1[2], &temp_ip_arr1[3],
             &temp_ip_arr2[0], &temp_ip_arr2[1], &temp_ip_arr2[2], &temp_ip_arr2[3],
            &flows[i].total_bytes, &flows[i].flow_duration, &flows[i].packet_count, &flows[i].avg_interarrival_time);

        if (matched != 13) {
            fprintf(stderr, RED "[ERROR] Something went wrong with reading file on line %i\n" CRESET, i+2);
            free(flows);
            fclose(fp);
            return NULL;
        }
        if (flows[i].packet_count == 0 && flows[i].total_bytes > 0) {
            fprintf(stderr, RED "[ERROR] Invalid data in the string No %i\n" CRESET, i+2);
            free(flows);
            fclose(fp);
            return NULL;
        }
        if (flows[i].flow_id < 0 || flows[i].total_bytes < 0 ||
            flows[i].flow_duration < 0 || flows[i].avg_interarrival_time < 0) {
            fprintf(stderr, RED "[ERROR] Invalid negative value on line %i\n" CRESET, i+2);
            free(flows);
            fclose(fp);
            return NULL;
        }
        if (flows[i].packet_count <= 0) {
            fprintf(stderr, RED "[ERROR] Can't compute avg packet len on line %i\n" CRESET, i+2);
            free(flows);
            fclose(fp);
            return NULL;
        }
        if (!check_ip(temp_ip_arr1, temp_ip_arr2)){
            fprintf(stderr, RED "[ERROR] Bad ip in flow no %i\n" CRESET, i);
            free(flows);
            fclose(fp);
            return NULL;
        }

        if (*max_id < flows[i].flow_id)
            *max_id = flows[i].flow_id;

        flows[i].avg_packet_len = flows[i].total_bytes / flows[i].packet_count;
    }

    fclose(fp);
    return flows;
}

int start(int argc, char** argv) {
    if (argc != 7){
        fprintf(stderr, RED "[ERROR] Wrong number of arguments\n" CRESET);
        return 1;
    }

    char* err_ptr = NULL;
    long target_clusters_num = strtol(argv[2], &err_ptr, 10);
    if (err_ptr == argv[2] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert N: got '%s'\n" CRESET, argv[2]);
        return 1;
    }

    double WB = strtod(argv[3], &err_ptr);
    if (err_ptr == argv[3] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WB: got '%s'\n" CRESET, argv[3]);
        return 1;
    }

    err_ptr = NULL;
    double WT = strtod(argv[4], &err_ptr);
    if (err_ptr == argv[4] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WT: got '%s'\n" CRESET, argv[4]);
        return 1;
    }

    err_ptr = NULL;
    double WD = strtod(argv[5], &err_ptr);
    if (err_ptr == argv[5] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WD: got '%s'\n" CRESET, argv[5]);
        return 1;
    }

    err_ptr = NULL;
    double WS = strtod(argv[6], &err_ptr);
    if (err_ptr == argv[6] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WS: got '%s'\n" CRESET, argv[6]);
        return 1;
    }

    int count = 0;
    int max_id = 0;
    flow *flows = read_file(argv[1], &count, &max_id);
    if (flows == NULL) {
        fprintf(stderr, RED "Error reading file\n" CRESET);
        return 1;
    }

    if (target_clusters_num > count) {
        fprintf(stderr, RED "[ERROR] can't make more clusters than we have flows\n" CRESET);
        free(flows);
        return 1;
    }

    int all_pairs = count * (count - 1) / 2;
    dist* dist_array = allocate_dist_arr(all_pairs);
    if (!dist_array) {
        free(flows);
        return 1;
    }

    calculate_dist(flows, WB, WT, WD, WS, count, dist_array);
    qsort(dist_array, all_pairs, sizeof(dist), compare_dist);

    UnionFind* uf = uf_init(flows, count, &max_id);
    if (!uf) {
        free(dist_array);
        free(flows);
        return 1;
    }

    // Запуск кластеризации с отладкой
    union_clustering(uf, dist_array, (int)target_clusters_num, all_pairs);

    // Финальное состояние
    debug_print_uf_state(uf, "FINAL STATE - Clustering complete!");

    uf_free(uf);
    free(dist_array);
    free(flows);
    return 0;
}

int main(int argc, char** argv){
    if (start(argc, argv) == 1) {
        return 1;
    }
    return 0;
}
