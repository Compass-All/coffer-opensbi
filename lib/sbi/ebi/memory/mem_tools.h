// #pragma once



// #include "mempool.h"

// #define KNRM  "\x1B[0m"
// #define KRED  "\x1B[31m"
// #define KGRN  "\x1B[32m"
// #define KYEL  "\x1B[33m"
// #define KBLU  "\x1B[34m"
// #define KMAG  "\x1B[35m"
// #define KCYN  "\x1B[36m"
// #define KWHT  "\x1B[37m"

// const char COLORS[8][8] = {KNRM, KRED, KGRN, KYEL, KBLU, KMAG, KCYN, KWHT};



// inline void dump_partition_ownership(){
//     int tmp_owner;
//     for (int i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
//         tmp_owner = memory_pool[i].owner;
//         if (tmp_owner != -1) {
//             sbi_printf("%s", COLORS[tmp_owner % 7 + 1]);
//         }
//         sbi_printf("%d ", tmp_owner);
//         if (tmp_owner != -1) {
//             sbi_printf("%s", COLORS[0]);
//         }
//     }
//     sbi_printf("\n");
// }