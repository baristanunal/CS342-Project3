#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <pthread.h>
#include "rm.h"


// global variables

int DA;  // indicates if deadlocks will be avoided or not
int N;   // number of processes
int M;   // number of resource types
int offset;
int ExistingRes[MAXR]; // Existing resources vector
int Available[MAXR];
int MaxDemand[MAXP][MAXR];
int Allocated[MAXP][MAXR];
int Need[MAXP][MAXR];
int Request[MAXP][MAXR];

pthread_t OriginalTid[MAXP];    // Original thread ids
int ThreadActive[MAXP];         // Current state of threads, 0 -> active || -1 -> terminated

pthread_mutex_t g_lock;
pthread_cond_t g_cv;

// end of global variables


int checkRequestSafety(int tid, int request[]) {    // returns 1 if safe, 0 otherwise.
    int safe = 1;

    int pool[M];
    int finish[N];

    // 1. Allocate resources
    for (int i = 0; i < M; ++i) {
        Allocated[tid][i] = Allocated[tid][i] + request[i];
        Available[i] = Available[i] - request[i];
        Need[tid][i] = Need[tid][i] - request[i];
    }

    // 2. Initialize Pool vector.
    for( int i = 0; i < M; i++ ) {
        pool[i] = Available[i];
    }

    // 3. Initialize Finish vector.
    for( int i = 0; i < N; i++ ) {
        finish[i] = 0;
    }

    // 4. Find a process that is not finished and with a need less than the pool of available resources.
    int found = 1;
    while (found) {
        found = 0;
        for (int i = 0; i < N; ++i) {
            if (finish[i] == 0) {
                int candidate = 1;
                for (int j = 0; j < M; ++j) {
                    if (pool[j] < Need[i][j]) {
                        candidate = 0;
                        break;
                    }
                }
                if (candidate) {
                    for (int j = 0; j < M; ++j) {
                        pool[j] = pool[j] + Allocated[i][j];
                    }
                    finish[i] = 1;
                    found = 1;
                }
            }
        }
    }

    // 5. Check if all processes are finished.
    for( int i = 0; i < N; i++ ) {
        if( finish[i] != 1 ) {   // state is unsafe
            safe = 0;
            break;
        }
    }

    // 6. Release resources.
    for (int i = 0; i < M; ++i) {
        Available[i] = Available[i] + request[i];
        Allocated[tid][i] = Allocated[tid][i] - request[i];
        Need[tid][i] = Need[tid][i] + request[i];
    }

    return safe;
}


int rm_thread_started(int tid)
{

    if (tid < 0 || tid >= N) {
        printf("Invalid thread ID!\n");
        return -1;
    }
    else {
        //printf("Thread %d has become alive.\n", tid);
        OriginalTid[tid] = pthread_self();
        ThreadActive[tid] = 0;
    }

    return 0;
}


int rm_thread_ended()
{
    // find the running thread id.
    for( int i = 0; i < N; i++ ){
        if( OriginalTid[i] == pthread_self() ){
            if( ThreadActive[i] != 0 ) {
                // thread_active[i] should be 0.
                //printf( "ERROR: Thread %d is already terminated!\n", i );
                return -1;
            }
            ThreadActive[i] = -1;   //set the activity to -1 if thread ended.
            //OriginalTid[i] = -1;    //set the tid in the arrays to -1 if thread ended.
            return 0;
        }
    }
    //printf( "ERROR: Thread not found during termination!\n" );
    return -1;
}


int rm_claim (int claim[])
{
    for (int i = 0; i < N; i++) {
        if (claim[i] > ExistingRes[i]) {
            //printf("ERROR: Claim exceeds existing resource instances!\n");
            return -1;
        }
    }

    int running_tid = -1;

    //find the running thread id.
    for( int i = 0; i < N; i++ ){
        if( OriginalTid[i] == pthread_self() ){
            running_tid = i;
        }
    }

    if(running_tid == -1) {
        //could not found the thread -- return -1
        return -1;
    }

    // populate MaxDemand and Need matrix with claim info if D.A.
    if (DA) {
        for( int i = 0; i < N; i++ ) {
            MaxDemand[running_tid][i] = claim[i];
            Need[running_tid][i] = claim[i];
        }
    }
    else {
        // no need for these matrices -- populate them with 0.
        for( int i = 0; i < N; i++ ) {
            MaxDemand[running_tid][i] = 0;
            Need[running_tid][i] = 0;
        }
    }




    return 0;
}


int rm_init(int p_count, int r_count, int r_exist[],  int avoid)
{
    // check the process & thread amounts
    if( ( p_count < 0 || p_count > MAXP ) || ( r_count < 0 ) || ( r_count > MAXP ) ){
        //printf("ERROR: Invalid amount of processes || threads! Cant be negative or bigger than 100!\n");
        return -1;
    }
    
    DA = avoid;
    N = p_count;
    M = r_count;

    offset = 3;
    if (M >= 100) {
        offset = 5;
    } else if (M > 9) {
        offset = 4;
    }

    // initialize the mutex lock
    pthread_mutex_init( &g_lock, NULL );

    //initialize the condition variable
    pthread_cond_init(&g_cv, NULL);

    // initialize (create) resources
    for (int i = 0; i < M; i++) {
        Available[i] = r_exist[i];
        ExistingRes[i] = r_exist[i];
    }
    // resources initialized (created)

    // initialize allocated, demand, and need arrays
    for( int i = 0; i < N; i++ ){
        for( int j = 0; j < M; j++ ){
            Allocated[i][j] = 0;
            MaxDemand[i][j] = 0;
            Request[i][j] = 0;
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
        if( OriginalTid[i] == pthread_self() ) {
            running_tid = i;
        }
    }

    // printf("\n Running tid: %d\n", running_tid);

    // Check if the thread is found, else --error--
    if (running_tid == -1) {
        //printf("ERROR: The thread can not be found in rm_request.\n");
        return -1;
    }

    pthread_mutex_lock(&g_lock);

    // Check if request is valid.
    for( int i = 0; i < M; i++ ) {
        if (request[i] > ExistingRes[i]) {
            //printf("ERROR: Thread %d requested more instances of resource type %d than available.\n", running_tid, i);
            pthread_mutex_unlock(&g_lock);
            return -1;
        }
        if( DA && Allocated[running_tid][i] + request[i] > MaxDemand[running_tid][i] ) {
            //printf( "ERROR: Sum of the request and allocated resources of thread #%d is greater than its maximum demand for resource #%d!\n", running_tid, i );
            pthread_mutex_unlock(&g_lock);
            return -1;
        }
    }

    // Add the valid request to Request Matrix.
    for (int i = 0; i < M; i++) {
        Request[running_tid][i] = Request[running_tid][i] + request[i];
    }

    // Check for availability of the resources.
    int available = 0;      // var for availability, 1: available - 0: unavailable

    while (!available) {

        available = 1;

        for (int i = 0; i < M; i++) {
            if (request[i] > Available[i]) {    // if a request exceeds the available amount, sources are not available.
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
        if ( DA ) {
            Need[running_tid][i] = Need[running_tid][i] - request[i];   // In case of D.A. -- Update the Need Matrix.
        }
        Allocated[running_tid][i] = Allocated[running_tid][i] + request[i];         // Update the Allocated Matrix.
        Available[i] = Available[i] - request[i];                                   // Update the Available.
    }

    // Update the Request Matrix.
    for (int i = 0; i < M; i++) {
        Request[running_tid][i] = Request[running_tid][i] - request[i];
    }

    pthread_mutex_unlock(&g_lock);

    return 0;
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
        //printf("ERROR: The thread can not be found in rm_release!\n");
        return -1;
    }

    pthread_mutex_lock(&g_lock);

    // 1. Check if amount of releases are valid.
    for( int i = 0; i < M; i++ ) {
        if( release[i] > Allocated[running_tid][i] ) {
            //printf("ERROR: Cannot release amount of resources more than allocated!\n");
            pthread_mutex_unlock(&g_lock);
            return -1;
        }
    }

    // 2. Release the resources.
    for( int i = 0; i < M; i++ ) {
        Allocated[running_tid][i] = Allocated[running_tid][i] - release[i]; // Update the Allocated.
        Available[i] = Available[i] + release[i];                           // Update the Available Resources.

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

    // 1. Let work and finish be vectors of length N and M, respectively.
    int work[M];
    int finish[N];
    int deadlock_count = 0;

    pthread_mutex_lock(&g_lock);

    for( int i = 0; i < M; i++ ) {
        work[i] = Available[i];
    }

    for ( int i = 0; i < N; i++ ) {
        finish[i] = 0;      // assume all processes are not finished
    }

    /*
    for( int i = 0; i < N; i++ ) {
        for( int j = 0; j < M; j++ ) {
            if( Request[i][j] != 0 ) { // if there is any request, change it to unfinished
                finish[i] = 0;
                break;
            }
        }
    }
     */

    // 2. Find a process that is not finished and request is less than or equal to work.
    int found = 1;
    while (found) {
        found = 0;
        for (int i = 0; i < N; i++) {
            if( finish[i] == 0 ) {
                int candidate = 1;
                for (int j = 0; j < M; j++) {
                    if (work[j] < Request[i][j]) {
                        candidate = 0;
                        break;
                    }
                }

                if (candidate) {

                    for (int j = 0; j < M; j++) {
                        work[j] = work[j] + Allocated[i][j];
                    }
                    finish[i] = 1;
                    found = 1;
                }
            }
        }
    }

    pthread_mutex_unlock(&g_lock);      // unlock mutex lock

    // 3. Check the deadlocked (unfinished) processes.
    for( int i = 0; i < N; i++ ) {
        if( finish[i] == 0 ){   // deadlocked process is encountered
            deadlock_count++;
        }
    }

    return (deadlock_count);
}


void rm_print_state (char hmsg[]) {

    //grab the lock
    pthread_mutex_lock(&g_lock);

    printf("\n#####################\n");
    //print the header message given with parameter.
    printf("%s\n", hmsg);
    printf("#####################\n");

    //Existing -- M types
    printf("-EXIST-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n     ");
    for (int i = 0; i < M; ++i) {
        printf("%-*d", offset, ExistingRes[i]);
    }
    printf("\n");

    //Available Vector -- M types
    printf("-AVAILABLE-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n     ");
    for (int i = 0; i < M; ++i) {
        printf("%-*d", offset, Available[i]);
    }
    printf("\n");

    //Allocation Matrix -- N threads , M types
    printf("-ALLOCATION-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n");
    for (int i = 0; i < N; ++i) {
        printf("T%d:  ", i);
        for (int j = 0; j < M; ++j) {
            printf("%-*d", offset, Allocated[i][j]);
        }
        printf("\n");
    }
    printf("\n");

    //Request Matrix -- N threads , M types
    printf("-REQUEST-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n");
    for (int i = 0; i < N; ++i) {
        printf("T%d:  ", i);
        for (int j = 0; j < M; ++j) {
            printf("%-*d", offset, Request[i][j]);
        }
        printf("\n");
    }
    printf("\n");

    //MaxDemand Matrix -- N threads , M types
    printf("-MAX DEMAND-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n");
    for (int i = 0; i < N; ++i) {
        printf("T%d:  ", i);
        for (int j = 0; j < M; ++j) {
            printf("%-*d", offset, MaxDemand[i][j]);
        }
        printf("\n");
    }
    printf("\n");

    //Need Matrix -- N threads , M types
    printf("-NEED-\n     ");
    for (int i = 0; i < M; ++i) {
        printf("R%-*d", offset - 1, i);
    }
    printf("\n");

    for (int i = 0; i < N; ++i) {
        printf("T%d:  ", i);
        for (int j = 0; j < M; ++j) {
            printf("%-*d", offset, Need[i][j]);
        }
        printf("\n");
    }

    //end of print state
    printf("######################\n");
    printf("\n");

    // Unlock mutex lock.
    pthread_mutex_unlock(&g_lock);

    return;
}
