#ifndef MAIN_H
#define MAIN_H

#include <stdbool.h>
#include <gtk/gtk.h>



#define MEMORY_SIZE 60
#define MAX_PROCESSES 10
#define MAX_LINE_LENGTH 100
#define NUM_QUEUES 4
#define MLFQ_LEVELS 4




extern const int quantumLevels[MLFQ_LEVELS];

typedef enum {
    EXECUTED_NORMALLY,
    BLOCKED_BY_SEMWAIT,
    BLOCKED_BY_MUTEX,
    TERMINATED,
    INSTRUCTION_COMPLETED, INSTRUCTION_BLOCKED, INSTRUCTION_FINISHED
} InstructionStatus;



typedef struct Node {
    int processId;
    struct Node* next;
} Node;

typedef struct Queue {
    Node* front;
    Node* rear;
} Queue;

typedef struct {
    bool isLocked;
    int ownerId;
    Queue blockedQueue;
} Mutex;

typedef enum { READY, RUNNING, BLOCKED, FINISHED } ProcessState;

typedef struct {
    int processId;
    ProcessState state;
    int priority;
    int memoryStart;
    int programCounter;
    int memoryEnd;
    int quantumRemaining;
    int currentQueueLevel;
    int timeInReadyQueue;
    int timeInBlockedQueue;
    bool blockedBySemaphore;
    bool justUnblocked;

    bool usedFullQuantum;
    bool waitingForInput;  

    
} PCB;

typedef struct {
    char filepath[100];
    int arrivalTime;
} ScheduledProcess;



extern int clockCycle;
extern int schedulerChoice;
extern PCB pcbTable[MAX_PROCESSES];
extern int pcbCount;
extern Queue readyQueues[NUM_QUEUES];
extern Mutex userInputMutex;
extern Mutex userOutputMutex;
extern Mutex fileMutex;
extern int rrQuantum;
extern char* memory[MEMORY_SIZE];
extern int currentlyRunningPID;
extern gboolean auto_run;
extern guint timeout_id;
extern ScheduledProcess pendingProcesses[10];
extern int pendingCount;



void scheduleFCFS();
void scheduleRR();
void scheduleMLFQ();

void runScheduler();
void resetSimulation(void);
void selectScheduler();

void initQueue(Queue* q);
void enqueue(Queue* q, int processId);
int dequeue(Queue* q);
bool isEmpty(Queue* q);
void initMutex(Mutex* mutex);

void createProcess(const char* filename, int arrivalTime);
const char* getStateName(ProcessState state);
InstructionStatus executeInstruction(PCB* process);

#endif 
