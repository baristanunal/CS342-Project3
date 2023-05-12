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
int MaxDemand[MAXP][MAXR];
int Allocated[MAXP][MAXR];
int Need[MAXP][MAXR];
int Request[MAXP][MAXR];

pthread_t OriginalTid[MAXP]; // Original thread ids
int ThreadActive[MAXP]; // Current state of threads, 0 -> active || -1 -> terminated

//..... other definitions/variables .....
//.....
//.....
pthread_mutex_t g_lock;
pthread_cond_t g_cv;

// end of global variables

int rm_thread_started(int tid)
{

    if (tid < 0 || tid >= N) {
        printf("Invalid thread ID!\n");
        return -1;
    }
    else {
        printf("Thread %d has become alive.", tid);
        OriginalTid[tid] = pthread_self();
        ThreadActive[tid] = 0;
    }

    return 0;
}


int rm_thread_ended()
{
    //find the running thread id.
    for( int i = 0; i < N; i++ ){
        if( OriginalTid[i] == pthread_self() ){
            if( ThreadActive[i] != 0 ) {
                // thread_active[i] should be 0.
                printf( "ERROR: Thread %d is already terminated!", i );
                return -1;
            }
            ThreadActive[i] = -1;
            return 0;
        }
    }
    printf( "ERROR: Thread not found during termination!" );
    return -1;
}

//TODO INIT NEED MATRIX && UPDATE MAX DEMAND MATRIX
int rm_claim (int claim[])
{
    for (int i = 0; i < N; i++) {
        if (claim[i] > ExistingRes[i]) {
            return -1; // Error: Claim exceeds existing resource instances
        }
    }

    int running_tid;

    //find the running thread id.
    for( int i = 0; i < N; i++ ){
        if( OriginalTid[i] == pthread_self() ){
            running_tid = i;
        }
    }

    // populate MaxDemand array with claim info
    for( int i = 0; i < N; i++ ) {
        MaxDemand[running_tid][i] = claim[i];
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

    // initialize the mutex lock
    pthread_mutex_init( &g_lock, NULL );

    // initialize (create) resources
    for (int i = 0; i < M; i++)
        ExistingRes[i] = r_exist[i];
    // resources initialized (created)

    //TODO: her thread N tane mi condition var initlicek? N * M tane cond_var olur?
    //initialize the condition variables
    for (int i = 0; i < N; i++) {
        pthread_cond_init(&g_cv, NULL);
    }

    // initialize allocated, demand, and need arrays
    for( int i = 0; i < N; i++ ){
        for( int j = 0; j < M; j++ ){
            Allocated[i][j] = 0;
            MaxDemand[i][j] = 0;
            Need[i][j] = 0;
        }
    }

    return 0;
}

int rm_request (int request[])
{
    // Set the running thread id to -1, then find the original tid.
    int running_tid = -1;

    // Find the running thread id.
    for( int i = 0; i < N; i++ ) {
        if( OriginalTid[i] == pthread_self() ){
            running_tid = i;
        }
    }

    // Check if the thread is found, else --error--
    if (running_tid == -1) {
        printf("ERROR: The thread can not be found...\n");
        return -1;
    }

    pthread_mutex_lock(&g_lock);

    // Check if request is valid.
    for( int i = 0; i < N; i++ ) {
        if( Allocated[running_tid][i] + request[i] > MaxDemand[running_tid][i] ) {
            printf( "ERROR: Sum of the request and allocated resources of thread #%d is greater than "
                    "its maximum demand for resource #%d!\n", running_tid, i );
            pthread_mutex_unlock(&g_lock);
            return -1;
        }
    }

    // Add the valid request to Request Matrix.
    for (int i = 0; i < M; i++) {
        Request[running_tid][i] += request[i];
    }

    // Check for availability of the resources.
    int available = 0;      // var for availability, 1: available - 0: unavailable

    while (!available) {

        available = 1;

        for (int i = 0; i < M; i++) {
            if (request[i] > ExistingRes[i]) {      // BREAK - if a request exceeds the available amount, sources are not available.
                available = 0;
                break;
            }
        }

        if (!available) {   // if the sources are not available, wait for signal to try again.
            pthread_cond_wait(&g_cv, &g_lock);
        }
    }

    if( DA ){   // deadlock avoidance -- check for safety
        while (!checkRequestSafety(running_tid, request)) { // if not safe, wait for signal to try again
            pthread_cond_wait(&g_cv, &g_lock);
        }
    }

    // Allocate the resources
    for (int i = 0; i < M; i++) {
        if ( DA != 0 ) {
            Need[running_tid][i] = Need[running_tid][i] - request[i];   // In case of D.A. -- Update the Need Matrix.
        }

        Allocated[running_tid][i] += request[i];        //Update the Allocated Matrix.
        ExistingRes[i] = ExistingRes[i] - request[i];   //Update the Existing Resources.
    }

    // Update the Request Matrix.
    for (int i = 0; i < M; i++) {
        Request[running_tid][i] = Request[running_tid][i] - request[i];
    }

    pthread_mutex_unlock(&g_lock);

    return 0;
}

int checkRequestSafety(int tid, int request[]) {    //returns 1 if safe, 0 otherwise.
    int safe = 1;

    int pool[M];
    int finish[N];

    // 1. Initialize Work vector.
    for( int i = 0; i < N; i++ ) {
        pool[i] = ExistingRes[i];
        finish[i] = 1;      // assume all processes are finished
    }

    // 2. Initialize Finish vector.
    for( int i = 0; i < N; i++ ) {
        finish[i] = 0;
    }

    // 3. Find a process that is not finished and with a need less than the pool of available resources.
    for( int i = 0; i < N; i++ ) {
        if( finish[i] == 0 ) {
            int valid = 1;
            for( int j = 0; j < M; j++ ){
                if( Need[i][j] > pool[j] ) {
                    valid = 0;
                    break;
                }
            }

            if( valid ){
                for( int j = 0; j < M; j++ ) {
                    pool[j] = pool[j] + Allocated[i][j];
                }
                finish[i] = 1;
            }
        }
    }

    // 4. Check if all processes are finished.
    for( int i = 0; i < N; i++ ) {
        if( finish[i] != 1 ){   // state is unsafe
            safe = 0;
            break;
        }
    }

    return safe;
}


int rm_release( int release[] ) {

    // Set the running thread id to -1, then find the original tid.
    int running_tid = -1;

    // Find the running thread id.
    for( int i = 0; i < N; i++ ) {
        if( OriginalTid[i] == pthread_self() ){
            running_tid = i;
        }
    }

    // Check if the thread is found, else --error--
    if (running_tid == -1) {
        printf("ERROR: The thread can not be found!\n");
        return -1;
    }

    pthread_mutex_lock(&g_lock);

    // 1. Check if amount of releases are valid.
    for( int i = 0; i < M; i++ ) {
        if( release[i] > Allocated[running_tid][i] ) {
            printf("ERROR: Cannot release amount of resources more than allocated!\n");
            return -1;
        }
    }

    // 2. Release the resources.
    for( int i = 0; i < M; i++ ) {
        Allocated[running_tid][i] = Allocated[running_tid][i] - release[i]; // Update the Allocated.
        ExistingRes[i] = ExistingRes[i] + release[i];                       // Update the Existing Resources.

        if (DA) {
            Need[running_tid][i] = Need[running_tid][i] + release[i];
        }
    }

    // 3. Wake up the blocked threads.
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_lock);

    return 0;
}


int rm_detection() {
    int ret = 0;

    // Set the running thread id to -1, then find the original tid.
    int running_tid = -1;

    // Find the running thread id.
    for( int i = 0; i < N; i++ ) {
        if( OriginalTid[i] == pthread_self() ){
            running_tid = i;
        }
    }

    // Check if the thread is found, else --error--
    if (running_tid == -1) {
        printf("ERROR: The thread can not be found...\n");
        return -1;
    }


    // 1. Let work and finish be vectors of length N and M, respectively.
    int work[M];
    int finish[N];

    for( int i = 0; i < N; i++ ) {
        work[i] = ExistingRes[i];
        finish[i] = 1;      // assume all processes are finished
    }

    for( int i = 0; i < N; i++ ) {
        if( Request[running_tid][i] != 0 ){     // if there is any request, change it to unfinished
            finish[i] = 0;
        }
    }

    // 2. Find an index i such that
    for( int i = 0; i < N; i++ ){
        if( finish[i] == 0 && request[i] <= work[i] ){

        }
    }

    return (ret);
}


void rm_print_state (char hmsg[]) {
    return;
}
