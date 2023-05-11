#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <pthread.h>
#include "rm.h"


// global variables

int DA;  // indicates if deadlocks will be avoided or not
int N;   // number of processes
int M;   // number of resource types
int ExistingRes[MAXR]; // Existing resources vector

//TODO decide pthread_t original_tid[MAXP]; instead of int?
int original_tid[MAXP]; // Original thread ids


//..... other definitions/variables .....
//.....
//.....
pthread_mutex_t g_lock;
pthread_cond_t g_cv_arr[MAXP];

// end of global variables

int rm_thread_started(int tid)
{

    if (tid < 0 || tid >= N) {
        printf("Invalid thread ID!\n");
        return -1;
    }
    else {
        printf("Thread %d has become alive.", tid);
        original_tid[tid] = int(pthread_self());
    }

    return 0;
}


int rm_thread_ended()
{
    int ret = 0;
    return (ret);
}


int rm_claim (int claim[])
{
    for (int i = 0; i < N; i++) {
        if (claim[i] > ExistingRes[i]) {
            return -1; // Error: Claim exceeds existing resource instances
        }
    }

    return 0;
}


int rm_init(int p_count, int r_count, int r_exist[],  int avoid)
{
    // check the process & thread amounts
    if( ( p_count < 0 || p_count > MAXP ) || ( r_count < 0 ) || ( r_count > MAXP ) ){
        printf("ERROR: Invalid amount of processes || threads! Cant be negative or bigger than 100. \n");
        return -1;
    }
    
    DA = avoid;
    N = p_count;
    M = r_count;
    // initialize (create) resources
    for (int i = 0; i < M; ++i)
        ExistingRes[i] = r_exist[i];
    // resources initialized (created)

    //initialize the condition variables
    for (int i = 0; i < N; ++i) {
        pthread_cond_init(&g_cv_arr[i], NULL);
    }

    return 0;
}


int rm_request (int request[])
{
    int ret = 0;
    
    return(ret);
}


int rm_release (int release[])
{
    int ret = 0;

    return (ret);
}


int rm_detection()
{
    int ret = 0;
    
    return (ret);
}


void rm_print_state (char hmsg[])
{
    return;
}
