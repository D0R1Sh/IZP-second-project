# Usage
---
compile with `cc -std=c11 -Wall -Wextra -Werror -pedantic flows.c -o flows -lm`
start with `./flows FILE [N WB WT WD WS]`
- FILE – file with data
-  N – number of clusters you want to get (N>0)
-  WB WT WD WS – weights
    -  WB – weight for total_bytes
    -  WT – weight for flow_duration
    -  WD – weight for avg_interarrival_time
    -  WS – weight for average packet length
  ----
# Description
----
Single linkage algorithm which is implemented in the form of union find algorithm.
Program reads data about a communication act of 2 computers in form of `[FLOW_ID SRC_IP DST_IP TOTAL_BYTES FLOW_DURATION PACKET_COUNT AVG_INTERARRIVAL]`.
After the validation of passed data program will compute the weighted Euclidean distance and clusterize data based on the smallest distances and N which user entered.
____
# Output
----
Program will print a result in this format:

Clusters:  
cluster 0: FLOW_ID1 FLOW_ID2 ...  
cluster 1: FLOW_ID3 FLOW_ID4 ...  
...
____
# Tests
___
You can run 3 tests, 1 official from school and 1 unofficial from students' discord. There is 1 "heavy" test, which is just an updated test.sh test for an extra load, but my code doesn't pass all 3 last "extra" tests due to the peculiarity of the algorithm.
All tests are run from root folder with `sh tests/test_name.sh`