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


/**  Created by Vladyslav Doroshenko during the 1st semester at FIT VUT
 *   https://github.com/D0R1Sh
 *
 *
 *  *   *   *   *   *   *   *   USAGE   *   *   *   *   *   *   *   *   *
 *                                                                      *
 *  cc -std=c11 -Wall -Wextra -Werror -pedantic flows.c -o flows        *
 *  $ ./flows FILE N WB WT WD WS                                        *
 *                                                                      *
 *  *   *   *   *   *   *   *   *   *   *   *   *   *   *   *   *   *   *
 *
 *  @param FILE - file where text data about flows is located
 *  @param N - number of clusters you want ot get
 *  @param WB - Weight for total_bytes.
 *  @param WT - Weight for flow_duration.
 *  @param WD - Weight for avg_interarrival_time.
 *  @param WS - Weight for average packet size (computed as total_bytes / packet_count).
 *
 *  You can read documentation which is on my GitHub
 */


//- - - - - - - - - - - - - - - - - -
// structure where flows are stored -
//- - - - - - - - - - - - - - - - - -
typedef struct flow {
    double total_bytes;
    double flow_duration;
    double packet_count;
    double avg_interarrival_time;
    double avg_packet_len;
    int flow_id;
} flow;


//- - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// structure where the distance between 2 points is stored  -
//- - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
typedef struct dist {
    int flow_id1;
    int flow_id2;
    double distance;
}dist;


//- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// structure representing cluster which can contain n points (flows)  -
//- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
typedef struct cluster {
    int* flows_idx_arr; // store only flows id
    int size;
} cluster;


//- - - - - - - - - - - - - - - - - - - - -
// structure for the union find algorithm -
//- - - - - - - - - - - - - - - - - - - - -
typedef struct {
    int* parent; // parent array
    int* rank; // rank array
    int size;
} UnionFind;


//============== FUNCTIONS DECLARATIONS ==============
UnionFind* uf_init(const flow* flows, int count, const int* max_id);
bool uf_union(UnionFind* uf, int x, int y);
int uf_find(UnionFind* uf, int x);
int union_clustering(int count, dist* array, long target_clusters_num, int all_pairs, UnionFind* uf);
dist* allocate_dist_arr(int count);
void calculate_dist(const flow* flows, double WB, double WT, double WD, double WS, int count, dist* array);
flow* read_file (const char* soubor, int* count, int* max_id);
int start(int argc, char** argv);
int compare_ints(const void* a, const void* b);
int compare_dist(const void* a, const void* b);
bool check_ip(const int *array1, const int* array2);
//============== FUNCTIONS DECLARATIONS ==============


//- - - - - - - - - - - - - - - - - - - - - - - - -
// searches for parent of x with path compression -
//- - - - - - - - - - - - - - - - - - - - - - - - -
int uf_find(UnionFind* uf, int x) {
    if (uf->parent[x] != x) {
        uf->parent[x] = uf_find(uf, uf->parent[x]);
    }
    return uf->parent[x];
}


//- - - - - - - - - - - - - - - - -
// allocate union find structure  -
//- - - - - - - - - - - - - - - - -
UnionFind* uf_init(const flow* flows, int count, const int* max_id) {
    UnionFind* uf = malloc(sizeof(UnionFind));
    if (!uf) {
        fprintf(stderr, RED "[ERROR] Failed to allocate UnionFind \n" CRESET);
        return NULL;
    }

    uf->size = *max_id + 1; //must add 1 because we won't have the biggest flow id

    uf->parent = calloc(uf->size, sizeof(int));
    if (!uf->parent) {
        fprintf(stderr, RED "[ERROR] Failed to allocate parent array \n" CRESET);
        free(uf);
        return NULL;
    }

    uf->rank = calloc(uf->size, sizeof(int));
    if (!uf->rank) {
        fprintf(stderr, RED "[ERROR] Failed to allocate rank array \n" CRESET);
        free(uf->parent);
        free(uf);
        return NULL;
    }

    // set unused indexes values to -1
    for (int i = 0; i < uf->size; i++) {
        uf->parent[i] = -1;
    }

    // at the start each point is a parent to themselves
    for (int i = 0; i < count; i++) {
        int flow_id = flows[i].flow_id;
        uf->parent[flow_id] = flow_id;
    }

    return uf;
}


//- - - - - - - - - - - - -
// unite 2 unions (trees) -
//- - - - - - - - - - - - -
bool uf_union(UnionFind* uf, int x, int y) {
    int x_root = uf_find(uf, x);
    int y_root = uf_find(uf, y);


    if (x_root == y_root) {
        return false;
    }

    // if y is higher -> y is parent
    // if x is higher -> x is parent
    // otherwise attach y to x and increase x rank
    if (uf->rank[x_root] < uf->rank[y_root]) {
        uf->parent[x_root] = y_root;
    } else if (uf->rank[x_root] > uf->rank[y_root]) {
        uf->parent[y_root] = x_root;
    } else {
        uf->parent[y_root] = x_root;
        uf->rank[x_root]++;
    }

    return true;
}


//- - - - - - - - - - - - - - -
// main clustering algorithm  -
//- - - - - - - - - - - - - - -
int union_clustering(int count, dist* array, long target_clusters_num, int all_pairs, UnionFind* uf) {

    // set the actual cluster num to count since each point is a separate cluster (tree) at the beginning
    int actual_clusters_num = count;

    // max iterations number is all pairs we can have number
    int max_iterations = all_pairs;


    // iterate through a dist array and merge points by the dist until we have N clusters (trees)
    for (int i = 0; actual_clusters_num > target_clusters_num && i < max_iterations; i++) {
        int flow_id1 = array[i].flow_id1;
        int flow_id2 = array[i].flow_id2;

        bool union_result = uf_union(uf, flow_id1, flow_id2);

        // if the result is true - we've added a point into the cluster
        // if the result is false - the point is already in the cluster
        if (union_result) {
            actual_clusters_num--;
        }

    }

    return actual_clusters_num;
}


//- - - - - - - - - - - - - -
// allocate distances array -
//- - - - - - - - - - - - - -
dist* allocate_dist_arr(int count) {
    dist* dist_array = malloc(sizeof(dist) * count);

    if (!dist_array) {
        fprintf(stderr, RED "[ERROR] Failed to allocate dist array \n" CRESET);
        return NULL;
    }
    return dist_array;
}


//- - - - - - - - - - - - - - - - - - -
// additional function for the qsort  -
//- - - - - - - - - - - - - - - - - - -
int compare_ints(const void* a, const void* b) {
    const int* int_a = a;
    const int* int_b = b;

    if (*int_a < *int_b) return -1;
    if (*int_a > *int_b) return 1;
    return 0;
}


//- - - - - - - - - - - - - - - - - - -
// additional function for the qsort  -
//- - - - - - - - - - - - - - - - - - -
int compare_dist(const void* a, const void* b) {
    const dist* d1 = a;
    const dist* d2 = b;

    if (d1->distance < d2->distance) return -1;
    if (d1->distance > d2->distance) return 1;

    return 0;
}


//- - - - - - - - - - - - - - -
// final clusters constructor -
//- - - - - - - - - - - - - - -
cluster* build_final_clusters(UnionFind* uf, flow* flows, int count, int* cluster_count, int max_id) {

    // calculate the sizes of the clusters (1*)
    int* cluster_sizes = calloc((max_id + 1), sizeof(int));

    for (int i = 0; i < count; i++) {
        int root = uf_find(uf, flows[i].flow_id);
        cluster_sizes[root]++; // (1*) how many points are there in each cluster
    }

    // create hash-table root -> cluster_idx
    int* root_to_cluster_idx = malloc(sizeof(int) * (max_id + 1));
    for (int i = 0; i <= max_id; i++) {
        root_to_cluster_idx[i] = -1;
    }

    // count the number of the clusters
    int clusters_num = 0;
    for (int i = 0; i <= max_id; i++) {
        if (cluster_sizes[i] > 0) { // the value in the cell we read is positive if we use this root (parent)
            root_to_cluster_idx[i] = clusters_num;
            clusters_num++;
        }
    }

    // allocate the exact amount of memory for each cluster
    cluster* clusters = malloc(sizeof(cluster) * clusters_num);
    if (!clusters) {
        fprintf(stderr, RED "[ERROR] Failed to allocate clusters\n" CRESET);
        free(root_to_cluster_idx);
        free(cluster_sizes);
        return NULL;
    }

    for (int i = 0; i <= max_id; i++) {
        if (cluster_sizes[i] > 0) {
            int cluster_idx = root_to_cluster_idx[i];
            clusters[cluster_idx].flows_idx_arr = malloc(sizeof(int) * cluster_sizes[i]);
            clusters[cluster_idx].size = 0;
        }
    }

    // init values in the clusters
    for (int i = 0; i < count; i++) {
        int fid = flows[i].flow_id;
        int root = uf_find(uf, fid);
        int cluster_idx = root_to_cluster_idx[root];

        clusters[cluster_idx].flows_idx_arr[clusters[cluster_idx].size++] = fid;
    }

    // sort each cluster by the id of the flow
    for (int i = 0; i < clusters_num; i++) {
        qsort(clusters[i].flows_idx_arr, clusters[i].size, sizeof(int), compare_ints);
    }

    // free all allocated arrays
    free(root_to_cluster_idx);
    free(cluster_sizes);

    *cluster_count = clusters_num;
    return clusters;
}


// - - - - - - - - - - - -
// qsort additional func -
// - - - - - - - - - - - -
int compare_clusters(const void* a, const void* b) {
    const cluster* c1 = a;
    const cluster* c2 = b;

    return c1->flows_idx_arr[0] - c2->flows_idx_arr[0];
}


// - - - - - - - - - - - -
// print final clusters  -
// - - - - - - - - - - - -
void print_clusters(cluster* clusters, int cluster_count) {
    // sort clusters by minimum id
    qsort(clusters, cluster_count, sizeof(cluster), compare_clusters);

    printf("Clusters:\n");
    for (int i = 0; i < cluster_count; i++) {
        printf("cluster %d:", i);
        for (int j = 0; j < clusters[i].size; j++) {
            printf(" %d", clusters[i].flows_idx_arr[j]);
        }
        printf("\n");
    }
}


// - - - - - - - - - - - -
// free clusters memory  -
// - - - - - - - - - - - -
void free_clusters(cluster* clusters, int count) {
    for (int i = 0; i < count; i++) {
        free(clusters[i].flows_idx_arr);
    }
    free(clusters);
}


//- - - - - - - - - - -
// free uf structure  -
//- - - - - - - - - - -
void free_uf(UnionFind* uf) {
    free(uf->parent);
    free(uf->rank);
    free(uf);
}


//- - - - - - - -
// validate ip  -
//- - - - - - - -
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


//- - - - - - - - - - - - - - - - - - - - -
// calculate distance between all points  -
//- - - - - - - - - - - - - - - - - - - - -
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


//- - - - - - - - - - - - - - - - - - - - - - - - -
// read file, validate data, allocate flows array -
//- - - - - - - - - - - - - - - - - - - - - - - - -
flow* read_file (const char* soubor, int* count, int* max_id) {
    FILE* fp = fopen(soubor, "r");
    if (fp == NULL) {
        fprintf(stderr, RED "[ERROR] Error opening file data.txt \n" CRESET);
        return NULL;
    }

    if (fscanf(fp, "count=%d", count) != 1 || *count <= 0) { //NOLINT
        fprintf(stderr, "Invalid first line (expected count = X) \n");
        fclose(fp);
        return NULL;
    }

    flow* flows = malloc(sizeof(flow) * *count);
    if (flows == NULL) {
        fprintf(stderr, "Flows allocation failed\n");
        fclose(fp);
        return NULL;
    }

    int matched = 0;
    int temp_ip_arr1[4];
    int temp_ip_arr2[4];
    for(int i = 0; i < *count; i++) {
        matched = fscanf(fp, "%i %i.%i.%i.%i %i.%i.%i.%i %lf %lf %lf %lf", &flows[i].flow_id, //NOLINT
             &temp_ip_arr1[0], &temp_ip_arr1[1], &temp_ip_arr1[2], &temp_ip_arr1[3],
             &temp_ip_arr2[0], &temp_ip_arr2[1], &temp_ip_arr2[2], &temp_ip_arr2[3],
            &flows[i].total_bytes, &flows[i].flow_duration, &flows[i].packet_count, &flows[i].avg_interarrival_time);


        ///*-*-*-*-*-*-* Error handling *-*-*-*-*-*-*/
        if (matched != 13) {
            if (matched == EOF) {
                fprintf(stderr, RED "[ERROR] Unexpected end of file on line %i\n" CRESET, i+2);
                free(flows);
                fclose(fp);
                return NULL;
            } else {
                fprintf(stderr, RED "[ERROR] Something went wrong with reading file on line %i\n" CRESET, i+2);
                free(flows);
                fclose(fp);
                return NULL;
            }
        }
        if (flows[i].packet_count == 0 && flows[i].total_bytes > 0) {
            fprintf(stderr, RED "[ERROR] Invalid data in the string No %i (total bytes > 0 but packet count is 0) \n" CRESET, i+2);
            free(flows);
            fclose(fp);
            return NULL;
        }
        if (flows[i].flow_id < 0 ||
                flows[i].total_bytes < 0 ||
                flows[i].flow_duration < 0 ||
                flows[i].avg_interarrival_time < 0) {
                    fprintf(stderr, RED "[ERROR] Invalid negative value on line %i\n" CRESET, i+2);
                    free(flows);
                    fclose(fp);
                    return NULL;
                }
        if (flows[i].packet_count <= 0) {
            fprintf(stderr, RED "[ERROR] Can't compute avg packet len on line %i"
            "(packet count is 0 -> division by 0)\n" CRESET, i+2);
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
        ///*-*-*-*-*-*-* Error handling *-*-*-*-*-*-*/

        if (*max_id < flows[i].flow_id)
            *max_id = flows[i].flow_id;

        // calculate average packet size
        flows[i].avg_packet_len = flows[i].total_bytes / flows[i].packet_count;

    }

    // double ip check
    // init the array of all ids and then flag them as 1 if id is not seen yet
    // if arr[id] = 1 -> id is already there -> we have double id in the file -> throw new ERROR
    bool* seen_ids = calloc(*max_id + 1, sizeof(bool));
    if (!seen_ids) {
        fprintf(stderr, RED "[ERROR] Failed to allocate memory for duplicate check\n" CRESET);
        free(flows);
        fclose(fp);
        return NULL;
    }

    for (int i = 0; i < *count; i++) {
        int fid = flows[i].flow_id;

        if (seen_ids[fid]) {
            fprintf(stderr, RED "[ERROR] Duplicate flow_id=%d found at line %d\n" CRESET,
                    fid, i + 2);
            free(seen_ids);
            free(flows);
            fclose(fp);
            return NULL;
        }

        seen_ids[fid] = true;
    }

    free(seen_ids);
    fclose(fp);
    return flows;
}


// - - - - - - - - - - - -
// qsort additional func -
// - - - - - - - - - - - -
int compare_flows_by_id(const void* a, const void* b) {
    const flow* f1 = a;
    const flow* f2 = b;

    if (f1->flow_id < f2->flow_id) return -1;
    if (f1->flow_id > f2->flow_id) return 1;
    return 0;
}


//- - - - - - - - - -
// "main" function  -
//- - - - - - - - - -
int start(int argc, char** argv) {


    if (argc != 2 && argc != 7){
        fprintf(stderr, RED "[ERROR] Wrong number of arguments\n" CRESET);
        return 1;
    }

    // read the file and check its validity
    int count = 0;
    int max_id = 0;
    flow *flows = read_file(argv[1], &count, &max_id);
    if (flows == NULL) {
        fprintf(stderr, RED "Error reading file\n" CRESET);
        return 1;
    }


    if (argc == 2 || atoi(argv[1]) == count) {
        // sort all flows by id
        qsort(flows, count, sizeof(flow), compare_flows_by_id);

        printf("Clusters:\n");
        for (int i = 0; i < count; i++) {
            printf("cluster %d: %d\n", i, flows[i].flow_id);
        }
        free(flows);
        return 0;
    }


    // conversion of weights with error check
    ///*-*-*-*-*-*-*-*-*-* Error handling *-*-*-*-*-*-*-*-*-*/
    char* err_ptr = NULL;
    long target_clusters_num = strtol(argv[2], &err_ptr, 10);
    if (err_ptr == argv[2] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert N: got '%s'\n" CRESET, argv[2]);
        free(flows);
        return 1;
    }
    if (target_clusters_num <= 0) {
        fprintf(stderr, RED "[ERROR] N must be positive integer\n" CRESET);
        free(flows);
        return 1;
    }

    double WB = strtod(argv[3], &err_ptr);
    if (err_ptr == argv[3] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WB: got '%s'\n" CRESET, argv[3]);
        free(flows);
        return 1;
    }

    err_ptr = NULL;
    double WT = strtod(argv[4], &err_ptr);
    if (err_ptr == argv[4] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WT: got '%s'\n" CRESET, argv[4]);
        free(flows);
        return 1;
    }

    err_ptr = NULL;
    double WD = strtod(argv[5], &err_ptr);
    if (err_ptr == argv[5] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WD: got '%s'\n" CRESET, argv[5]);
        free(flows);
        return 1;
    }

    err_ptr = NULL;
    double WS = strtod(argv[6], &err_ptr);
    if (err_ptr == argv[6] || *err_ptr != '\0') {
        fprintf(stderr, RED "[ERROR] Failed to convert WS: got '%s'\n" CRESET, argv[6]);
        free(flows);
        return 1;
    }
    ///*-*-*-*-*-*-*-*-*-* Error handling *-*-*-*-*-*-*-*-*-*/

    // check if N is smaller than count (we can't make more clusters than we have flows)
    if (target_clusters_num > count) {
        fprintf(stderr, RED "[ERROR] can't make more clusters than we have flows (got too big N in parameters) \n");
        free(flows);
        return 1;
    }

    // all necessary distances we need between all points without repetitions
    int all_pairs = count * (count - 1) / 2;
    dist* dist_array = allocate_dist_arr(all_pairs);
    if (!dist_array) {
        free(flows);
        return 1;
    }

    // calculate all distances between all points without calculating the same distance twice
    // and fill them in 1D array of structures dist
    calculate_dist(flows, WB, WT, WD, WS, count, dist_array);

    // sort array so we know that the smallest distances are at the start of the array
    qsort(dist_array, all_pairs, sizeof(dist), compare_dist);

    // allocate the tree for the Union find algorithm
    UnionFind* uf = uf_init(flows, count, &max_id);
    if (!uf) {
        free(dist_array);
        free(flows);
        return 1;
    }

    // start the clustering process
    union_clustering(count, dist_array, target_clusters_num, all_pairs, uf);

    // make final clusters
    int final_cluster_count = 0;
    cluster* final_clusters = build_final_clusters(uf, flows, count, &final_cluster_count, max_id);
    if (!final_clusters) {
        free(dist_array);
        free(flows);
        return 1;
    }

    print_clusters(final_clusters, final_cluster_count);

    // free all dynamic memory on the exit
    free_clusters(final_clusters, final_cluster_count);
    free_uf(uf);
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
