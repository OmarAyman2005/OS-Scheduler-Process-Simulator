#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "gui.h"
#include "main.h"



const int quantumLevels[MLFQ_LEVELS] = {1, 2, 4, 8};
int nextFreeMemoryIndex = 0;
int pcbCount = 0;
int schedulerChoice = 0;
int rrQuantum = 2;
int clockCycle = 0;
int currentlyRunningPID = -1;
gboolean auto_run = FALSE;
guint timeout_id = 0;


PCB pcbTable[MAX_PROCESSES];
char* memory[MEMORY_SIZE];
Queue readyQueues[NUM_QUEUES];
Mutex userInputMutex, userOutputMutex, fileMutex;
ScheduledProcess pendingProcesses[10];
int pendingCount = 0;
bool wasBlockedThisCycle = false;

void initQueue(Queue* q) {
    q->front = q->rear = NULL;
}

void enqueue(Queue* q, int processId) {
    pcbTable[processId].timeInReadyQueue = 0;

    for (int i = 0; i < NUM_QUEUES; i++) {
        if (&readyQueues[i] == q) {
            pcbTable[processId].currentQueueLevel = i;
            pcbTable[processId].quantumRemaining = quantumLevels[i];
            break;
        }
    }

    Node* newNode = (Node*)malloc(sizeof(Node));
    newNode->processId = processId;
    newNode->next = NULL;

    if (!q->rear) q->front = q->rear = newNode;
    else {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}

int dequeue(Queue* q) {
    if (!q->front) return -1;
    Node* temp = q->front;
    int pid = temp->processId;
    q->front = q->front->next;
    if (!q->front) q->rear = NULL;
    free(temp);
    return pid;
}

bool isEmpty(Queue* q) {
    return q->front == NULL;
}

void initMutex(Mutex* mutex) {
    mutex->isLocked = false;
    mutex->ownerId = -1;
    initQueue(&(mutex->blockedQueue));
}

void initMemory() {
    for (int i = 0; i < MEMORY_SIZE; i++) memory[i] = NULL;
}

const char* getStateName(ProcessState state) {
    switch (state) {
        case READY: return "READY";
        case RUNNING: return "RUNNING";
        case BLOCKED: return "BLOCKED";
        case FINISHED: return "FINISHED";
        default: return "UNKNOWN";
    }
}

void createProcess(const char* filename, int arrivalTime) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("Error: Cannot open file %s\n", filename);
        return;
    }

    char buffer[MAX_LINE_LENGTH];
    int instructionsCount = 0;
    while (fgets(buffer, sizeof(buffer), file)) instructionsCount++;
    rewind(file);

   
    int totalNeeded = instructionsCount + 1 + 3;
    if (nextFreeMemoryIndex + totalNeeded > MEMORY_SIZE) {
        printf("Error: Not enough memory for process!\n");
        fclose(file);
        return;
    }

    int startIndex = nextFreeMemoryIndex;
    int memIndex = startIndex;

    while (fgets(buffer, sizeof(buffer), file)) {
        buffer[strcspn(buffer, "\n")] = 0;
        memory[memIndex] = (char*)malloc(strlen(buffer) + 1);
        strcpy(memory[memIndex], buffer);
        memIndex++;
    }

    
    memory[memIndex++] = strdup("__END__");

    
    for (int i = 0; i < 3; i++) memory[memIndex++] = NULL;

    fclose(file);

    PCB pcb = {
        .processId = pcbCount,
        .state = READY,
        .priority = 1,
        .programCounter = startIndex,
        .memoryStart = startIndex,
        .memoryEnd = memIndex - 1,
        .quantumRemaining = quantumLevels[0],
        .currentQueueLevel = 0,
        .timeInReadyQueue = 0,
        .timeInBlockedQueue = 0,
        .blockedBySemaphore = false,
        .usedFullQuantum = false,
        .waitingForInput = false,
    };

    pcbTable[pcbCount++] = pcb;
    nextFreeMemoryIndex = memIndex;

    printf("Process %d loaded from %s, Memory [%d-%d], Queue Level: %d, Quantum: %d\n",
           pcb.processId, filename, pcb.memoryStart, pcb.memoryEnd, pcb.currentQueueLevel, pcb.quantumRemaining);
}


InstructionStatus executeInstruction(PCB* process) {
    int pc = process->programCounter;

    
    if (pc > process->memoryEnd || memory[pc] == NULL || strcmp(memory[pc], "__END__") == 0) {
        process->state = FINISHED;
        char buffer[128];
        sprintf(buffer, "Process P%d has finished.", process->processId);
        append_log(buffer);
        return INSTRUCTION_FINISHED;
    }

    char buffer[256];
    sprintf(buffer, "[Execute] P%d: %s", process->processId, memory[pc]);
    append_log(buffer);

    char instruction[MAX_LINE_LENGTH];
    strcpy(instruction, memory[pc]);
    char* command = strtok(instruction, " ");
    if (!command) {
        process->programCounter++;
        return INSTRUCTION_COMPLETED;
    }

    
    if (strcmp(command, "assign") == 0) {
        char* var = strtok(NULL, " ");
        char* val = strtok(NULL, " ");

        if (!var || !val) {
            process->programCounter++;
            return INSTRUCTION_COMPLETED;
        }

        if (strcmp(val, "input") == 0) {
            char msg[100];
            sprintf(msg, "Enter value for %s:", var);
            char* input = show_input_dialog(msg);
            if (input) {
                char entry[MAX_LINE_LENGTH];
                sprintf(entry, "%s:%s", var, input);
                for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
                    if (memory[i] == NULL) {
                        memory[i] = strdup(entry);
                        break;
                    }
                }
                free(input);
            }

            process->waitingForInput = true;
            process->programCounter++;
            return INSTRUCTION_COMPLETED;
        } else if (strcmp(val, "readFile") == 0) {
            char* fileVar = strtok(NULL, " ");
            char filename[100] = "";
            for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
                if (memory[i]) {
                    char key[50], value[50];
                    sscanf(memory[i], "%[^:]:%s", key, value);
                    if (strcmp(key, fileVar) == 0) {
                        strcpy(filename, value);
                        break;
                    }
                }
            }

            FILE* file = fopen(filename, "r");
            if (file) {
                char line[MAX_LINE_LENGTH];
                fgets(line, sizeof(line), file);
                fclose(file);

                char entry[MAX_LINE_LENGTH];
                sprintf(entry, "%s:%s", var, line);
                for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
                    if (memory[i] == NULL) {
                        memory[i] = strdup(entry);
                        break;
                    }
                }
            } else {
                append_log("readFile failed.");
                process->state = FINISHED;
                return INSTRUCTION_FINISHED;
            }
        } else {
            char entry[MAX_LINE_LENGTH];
            sprintf(entry, "%s:%s", var, val);
            for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
                if (memory[i] == NULL) {
                    memory[i] = strdup(entry);
                    break;
                }
            }
        }
    }

    
    else if (strcmp(command, "print") == 0) {
        char* var = strtok(NULL, " ");
        for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
            if (memory[i]) {
                char key[50], val[100];
                sscanf(memory[i], "%[^:]:%s", key, val);
                if (strcmp(key, var) == 0) {
                    append_log(memory[i]);
                    break;
                }
            }
        }
    }

    
    else if (strcmp(command, "printFromTo") == 0) {
        char* x = strtok(NULL, " ");
        char* y = strtok(NULL, " ");
        int from = -1, to = -1;
        for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
            if (memory[i]) {
                char key[50], val[50];
                sscanf(memory[i], "%[^:]:%s", key, val);
                if (strcmp(key, x) == 0) from = atoi(val);
                if (strcmp(key, y) == 0) to = atoi(val);
            }
        }

        if (from != -1 && to != -1) {
            for (int i = from; i <= to; i++) {
                sprintf(buffer, "%d", i);
                append_log(buffer);
            }
        }
    }

   
    else if (strcmp(command, "writeFile") == 0) {
        char* fileVar = strtok(NULL, " ");
        char* dataVar = strtok(NULL, " ");
        char filename[100] = "", data[100] = "";

        for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
            if (memory[i]) {
                char key[50], val[100];
                sscanf(memory[i], "%[^:]:%s", key, val);
                if (strcmp(key, fileVar) == 0) strcpy(filename, val);
                if (strcmp(key, dataVar) == 0) strcpy(data, val);
            }
        }

        FILE* f = fopen(filename, "w");
        if (f) {
            fprintf(f, "%s", data);
            fclose(f);
            sprintf(buffer, "File %s written.", filename);
            append_log(buffer);
        }
    }

    
    else if (strcmp(command, "readFile") == 0) {
        char* fileVar = strtok(NULL, " ");
        char filename[100] = "";

        for (int i = process->memoryStart; i <= process->memoryEnd; i++) {
            if (memory[i]) {
                char key[50], val[100];
                sscanf(memory[i], "%[^:]:%s", key, val);
                if (strcmp(key, fileVar) == 0) {
                    strcpy(filename, val);
                    break;
                }
            }
        }

        FILE* f = fopen(filename, "r");
        if (f) {
            while (fgets(buffer, sizeof(buffer), f)) {
                append_log(buffer);
            }
            fclose(f);
        } else {
            sprintf(buffer, "Error: File %s not found.", filename);
            append_log(buffer);
            process->state = FINISHED;
            return INSTRUCTION_FINISHED;
        }
    }

    
    else if (strcmp(command, "semWait") == 0) {
        char* res = strtok(NULL, " ");
        Mutex* mutex = NULL;
        if (strcmp(res, "userInput") == 0) mutex = &userInputMutex;
        else if (strcmp(res, "userOutput") == 0) mutex = &userOutputMutex;
        else if (strcmp(res, "file") == 0) mutex = &fileMutex;

        if (!mutex->isLocked) {
            mutex->isLocked = true;
            mutex->ownerId = process->processId;
        } else if (mutex->ownerId != process->processId) {
            enqueue(&(mutex->blockedQueue), process->processId);
            process->state = BLOCKED;
            return INSTRUCTION_BLOCKED;
        }
    }

   
    else if (strcmp(command, "semSignal") == 0) {
        char* res = strtok(NULL, " ");
        Mutex* mutex = NULL;
        if (strcmp(res, "userInput") == 0) mutex = &userInputMutex;
        else if (strcmp(res, "userOutput") == 0) mutex = &userOutputMutex;
        else if (strcmp(res, "file") == 0) mutex = &fileMutex;

        if (mutex->ownerId == process->processId) {
            if (!isEmpty(&(mutex->blockedQueue))) {
                int pid = dequeue(&(mutex->blockedQueue));
                mutex->ownerId = pid;
                PCB* unblockedProcess = &pcbTable[pid];
                unblockedProcess->state = READY;
                unblockedProcess->quantumRemaining = quantumLevels[unblockedProcess->currentQueueLevel];
                unblockedProcess->blockedBySemaphore = false;
                enqueue(&readyQueues[unblockedProcess->currentQueueLevel], pid);
            } else {
                mutex->isLocked = false;
                mutex->ownerId = -1;
            }
        }
    }

    
    process->programCounter++;

    
    if (process->programCounter > process->memoryEnd || memory[process->programCounter] == NULL || strcmp(memory[process->programCounter], "__END__") == 0) {
        process->state = FINISHED;
        sprintf(buffer, "Process P%d has finished.", process->processId);
        append_log(buffer);
        return INSTRUCTION_FINISHED;
    } else if (process->state != BLOCKED) {
        process->state = READY;
    }

    return INSTRUCTION_COMPLETED;
}


void scheduleFCFS() {
    static int currentFCFSPid = -1;

    
    if (currentFCFSPid == -1) {
        currentFCFSPid = dequeue(&readyQueues[0]);
        if (currentFCFSPid == -1) return;  
    }

    PCB* p = &pcbTable[currentFCFSPid];

    
    p->state = RUNNING;
    InstructionStatus status = executeInstruction(p);

    
    if (p->state == BLOCKED || p->state == FINISHED) {
        currentFCFSPid = -1;  
    }
    
}




void scheduleRR() {
    static int currentRRPid = -1; 
    static int quantumUsed = 0;

    
    if (currentRRPid == -1) {
        if (isEmpty(&readyQueues[0])) return;

        currentRRPid = dequeue(&readyQueues[0]);
        quantumUsed = 0;
    }

    PCB* p = &pcbTable[currentRRPid];

    if (p->state != READY && p->state != RUNNING) {
       
        currentRRPid = -1;
        return;
    }

    p->state = RUNNING;

    InstructionStatus status = executeInstruction(p);
    quantumUsed++;

    
    if (p->state == BLOCKED || p->state == FINISHED) {
        currentRRPid = -1;
        return;
    }

    if (quantumUsed >= rrQuantum) {
        p->quantumRemaining = rrQuantum; 
        enqueue(&readyQueues[0], p->processId);
        currentRRPid = -1;
        return;
    }

    
}


void scheduleMLFQ() {
    PCB* p = NULL;

   
    if (currentlyRunningPID != -1) {
        p = &pcbTable[currentlyRunningPID];

       
        if (p->state == READY || p->state == RUNNING) {
            p->state = RUNNING;

            InstructionStatus status = executeInstruction(p);
            p->quantumRemaining--;

            if (p->state == BLOCKED || p->state == FINISHED) {
                currentlyRunningPID = -1;
                return;
            }

            if (p->quantumRemaining == 0) {
                
                if (p->currentQueueLevel < NUM_QUEUES - 1) {
                    p->currentQueueLevel++;
                }

                p->quantumRemaining = quantumLevels[p->currentQueueLevel];
                enqueue(&readyQueues[p->currentQueueLevel], p->processId);
                currentlyRunningPID = -1;
            }

            return;
        } else {
            currentlyRunningPID = -1; 
        }
    }

    
    for (int level = 0; level < NUM_QUEUES; level++) {
        if (!isEmpty(&readyQueues[level])) {
            int pid = dequeue(&readyQueues[level]);
            p = &pcbTable[pid];
            currentlyRunningPID = pid;
            p->state = RUNNING;
            p->quantumRemaining = quantumLevels[p->currentQueueLevel]; 
            break;
        }
    }

    
    if (p) {
        InstructionStatus status = executeInstruction(p);
        p->quantumRemaining--;

        if (p->state == BLOCKED || p->state == FINISHED) {
            currentlyRunningPID = -1;
        } else if (p->quantumRemaining == 0) {
            if (p->currentQueueLevel < NUM_QUEUES - 1) {
                p->currentQueueLevel++;
            }
            p->quantumRemaining = quantumLevels[p->currentQueueLevel];
            enqueue(&readyQueues[p->currentQueueLevel], p->processId);
            currentlyRunningPID = -1;
        }
    }
}

void semSignalHandler(Mutex* mutex) {
    if (!isEmpty(&(mutex->blockedQueue))) {
        int pid = dequeue(&(mutex->blockedQueue));
        PCB* p = &pcbTable[pid];
        p->state = READY;
        p->quantumRemaining = quantumLevels[p->currentQueueLevel];
        p->blockedBySemaphore = false;
        enqueue(&readyQueues[p->currentQueueLevel], pid);
        mutex->ownerId = pid;
    } else {
        mutex->isLocked = false;
        mutex->ownerId = -1;
    }
}





void runScheduler() {
   
    for (int i = 0; i < pendingCount;) {
        if (pendingProcesses[i].arrivalTime == clockCycle) {
            createProcess(pendingProcesses[i].filepath, clockCycle);
            enqueue(&readyQueues[0], pcbTable[pcbCount - 1].processId);
            for (int j = i; j < pendingCount - 1; j++) {
                pendingProcesses[j] = pendingProcesses[j + 1];
            }
            pendingCount--;
        } else {
            i++;
        }
    }

    switch (schedulerChoice) {
        case 1:
            scheduleFCFS();
            break;
        case 2:
            scheduleRR();
            break;
        case 3:
            scheduleMLFQ();
            break;
    }

    for (int i = 0; i < pcbCount; i++) {
        if (pcbTable[i].state == READY)
            pcbTable[i].timeInReadyQueue++;
        else if (pcbTable[i].state == BLOCKED)
            pcbTable[i].timeInBlockedQueue++;
    }

    clockCycle++;
    update_gui();

    
    bool allFinished = true;
    for (int i = 0; i < pcbCount; i++) {
        if (pcbTable[i].state != FINISHED) {
            allFinished = false;
            break;
        }
    }
    if (pendingCount > 0) allFinished = false;

    if (allFinished && !auto_run) {
        
        gtk_widget_set_sensitive(step_button, FALSE);
        gtk_widget_set_sensitive(auto_button, FALSE);
        gtk_widget_set_sensitive(start_button, FALSE);
    }
    
}

void resetSimulation() {
    
    for (int i = 0; i < MEMORY_SIZE; i++) {
        if (memory[i]) {
            free(memory[i]);
            memory[i] = NULL;
        }
    }

    
    pcbCount = 0;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        pcbTable[i].state = FINISHED;
        pcbTable[i].timeInReadyQueue = 0;
        pcbTable[i].timeInBlockedQueue = 0;
        pcbTable[i].currentQueueLevel = 0;
        pcbTable[i].programCounter = 0;
        pcbTable[i].blockedBySemaphore = false;
    }

    
    for (int i = 0; i < NUM_QUEUES; i++) {
        initQueue(&readyQueues[i]);
    }

    
    initMutex(&userInputMutex);
    initMutex(&userOutputMutex);
    initMutex(&fileMutex);

    
    nextFreeMemoryIndex = 0;
    clockCycle = 0;
    currentlyRunningPID = -1;
    pendingCount = 0;

    auto_run = FALSE;
    if (timeout_id) {
        g_source_remove(timeout_id);
        timeout_id = 0;
    }

    gtk_widget_set_sensitive(start_button, TRUE);
    gtk_widget_set_sensitive(step_button, TRUE);
    gtk_widget_set_sensitive(auto_button, TRUE);

    append_log("Simulation reset complete. No processes loaded.");
    update_gui();  
}

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

    initMemory();
    for (int i = 0; i < NUM_QUEUES; i++) initQueue(&readyQueues[i]);
    initMutex(&userInputMutex);
    initMutex(&userOutputMutex);
    initMutex(&fileMutex);

    create_main_window();

    gtk_main();
    return 0;
}
