// gui.c
#include "gui.h"
#include "main.h"
#include <stdio.h>

GtkWidget *main_window;
GtkWidget *start_button;
GtkWidget *step_button;
GtkWidget *auto_button;
GtkWidget *reset_button;
GtkWidget *scheduler_combo;
GtkWidget *quantum_entry;
GtkWidget *process_list;
GtkWidget *memory_grid;
GtkWidget *mutex_status_labels[3];
GtkWidget *log_text_view;
GtkWidget *clock_label;
GtkWidget *scheduler_label;
GtkWidget *ready_queue_view;
GtkWidget *blocked_queue_view;
GtkWidget *memory_view;
GtkWidget *quantum_label;
GtkWidget *total_processes_label;








void append_log(const char* message) {
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(log_text_view));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buffer, &end);
    gtk_text_buffer_insert(buffer, &end, message, -1);
    gtk_text_buffer_insert(buffer, &end, "\n", -1);
}

void update_gui() {
    
    char clock_buf[64];
    sprintf(clock_buf, "Clock Cycle: %d", clockCycle);
    gtk_label_set_text(GTK_LABEL(clock_label), clock_buf);

    const char *sched_name = "Unknown";
    if (schedulerChoice == 1) sched_name = "FCFS";
    else if (schedulerChoice == 2) sched_name = "Round Robin";
    else if (schedulerChoice == 3) sched_name = "MLFQ";
    gtk_label_set_text(GTK_LABEL(scheduler_label), sched_name);

    
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[0]), userInputMutex.isLocked ? "Locked" : "Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[1]), userOutputMutex.isLocked ? "Locked" : "Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[2]), fileMutex.isLocked ? "Locked" : "Unlocked");

    
    update_clock_label();
    char process_buf[64];
    sprintf(process_buf, "Total Processes: %d", pcbCount);
    gtk_label_set_text(GTK_LABEL(total_processes_label), process_buf);

    update_memory_view();
    update_ready_queue_view();
    update_blocked_queue_view();
    update_process_list_view();
    update_mutex_labels();  

}

int getPriorityFromLevel(int level) {
    
    return level + 1;
}



static gboolean auto_execute(gpointer data) {
    if (!auto_run) return G_SOURCE_REMOVE;

    runScheduler();  
    update_gui();    

    
    bool all_finished = true;
    for (int i = 0; i < pcbCount; i++) {
        if (pcbTable[i].state != FINISHED) {
            all_finished = false;
            break;
        }
    }
    if (pendingCount > 0) all_finished = false;

    if (all_finished) {
        append_log("All processes have finished. Simulation ended.");
        auto_run = FALSE;
        if (timeout_id) {
            g_source_remove(timeout_id);
            timeout_id = 0;
        }
    
        gtk_widget_set_sensitive(start_button, FALSE);
        gtk_widget_set_sensitive(step_button, FALSE);
        gtk_widget_set_sensitive(auto_button, FALSE);
        return G_SOURCE_REMOVE;
    }
    

    return G_SOURCE_CONTINUE;  
}





void on_start_clicked(GtkButton *button, gpointer user_data) {
    const gchar *selected_scheduler = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(scheduler_combo));

    if (selected_scheduler == NULL) {
        append_log("Please select a scheduler.");
        return;
    }

    
    if (g_strcmp0(selected_scheduler, "FCFS") == 0) {
        schedulerChoice = 1;
        append_log("Scheduler Selected: FCFS");
    } 
    else if (g_strcmp0(selected_scheduler, "Round Robin") == 0) {
        schedulerChoice = 2;
        const gchar *quantum_text = gtk_entry_get_text(GTK_ENTRY(quantum_entry));
        if (quantum_text && strlen(quantum_text) > 0) {
            rrQuantum = atoi(quantum_text);
            char buffer[100];
            sprintf(buffer, "Scheduler Selected: Round Robin, Quantum = %d", rrQuantum);
            append_log(buffer);
        } else {
            append_log("Error: Quantum must be specified for Round Robin!");
            return;
        }
    }
    
    else if (g_strcmp0(selected_scheduler, "MLFQ") == 0) {
        schedulerChoice = 3;
        append_log("Scheduler Selected: MLFQ");
    }

    
    for (int i = 0; i < pcbCount; i++) {
        if (pcbTable[i].state == READY) {
            enqueue(&readyQueues[0], pcbTable[i].processId);
        }
    }

    append_log("Simulation Started.");

    update_gui();

    gtk_widget_set_sensitive(start_button, FALSE);
}

void update_clock_label() {
    char buffer[64];
    sprintf(buffer, "Clock Cycle: %d", clockCycle);
    gtk_label_set_text(GTK_LABEL(clock_label), buffer);
}

void update_mutex_labels() {
    char buffer[128];

    if (userInputMutex.isLocked)
        sprintf(buffer, "Locked by P%d", userInputMutex.ownerId);
    else
        sprintf(buffer, "Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[0]), buffer);

    if (userOutputMutex.isLocked)
        sprintf(buffer, "Locked by P%d", userOutputMutex.ownerId);
    else
        sprintf(buffer, "Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[1]), buffer);

    if (fileMutex.isLocked)
        sprintf(buffer, "Locked by P%d", fileMutex.ownerId);
    else
        sprintf(buffer, "Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[2]), buffer);
}





char* show_input_dialog(const char* prompt_message) {
    GtkWidget *dialog, *content_area, *entry;
    GtkDialogFlags flags = GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT;

    dialog = gtk_dialog_new_with_buttons("Input Required",
                                         GTK_WINDOW(main_window),
                                         flags,
                                         "_OK",
                                         GTK_RESPONSE_OK,
                                         "_Cancel",
                                         GTK_RESPONSE_CANCEL,
                                         NULL);
    content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));

    GtkWidget *label = gtk_label_new(prompt_message);
    gtk_container_add(GTK_CONTAINER(content_area), label);

    entry = gtk_entry_new();
    gtk_container_add(GTK_CONTAINER(content_area), entry);

    gtk_widget_show_all(dialog);

    char* user_input = NULL;

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *text = gtk_entry_get_text(GTK_ENTRY(entry));
        user_input = g_strdup(text); 

    gtk_widget_destroy(dialog);
    return user_input;
}
}

void update_ready_queue_view() {
    GtkListStore *store = gtk_list_store_new(5, G_TYPE_INT, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT);
    GtkTreeIter iter;

    gtk_tree_view_set_model(GTK_TREE_VIEW(ready_queue_view), GTK_TREE_MODEL(store));

    for (int i = 0; i < NUM_QUEUES; i++) {
        Node *temp = readyQueues[i].front;
        while (temp) {
            gtk_list_store_append(store, &iter);
            PCB pcb = pcbTable[temp->processId];

            const char* state_str = "READY";
            if (pcb.state == RUNNING) state_str = "RUNNING";
            else if (pcb.state == BLOCKED) state_str = "BLOCKED";

            gtk_list_store_set(store, &iter,
                0, pcb.processId,
                1, getPriorityFromLevel(pcb.currentQueueLevel),
                2, state_str,
                3, pcb.timeInReadyQueue,
                4, pcb.currentQueueLevel,
                -1);

            temp = temp->next;
        }
    }

    g_object_unref(store);
}






void update_blocked_queue_view() {
    GtkListStore *store = gtk_list_store_new(3, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT);
    GtkTreeIter iter;

    gtk_tree_view_set_model(GTK_TREE_VIEW(blocked_queue_view), GTK_TREE_MODEL(store));

    Mutex* mutexes[] = { &userInputMutex, &userOutputMutex, &fileMutex };
    const char* mutex_names[] = { "userInput", "userOutput", "file" };

    for (int m = 0; m < 3; m++) {
        Node* temp = mutexes[m]->blockedQueue.front;
        while (temp) {
            gtk_list_store_append(store, &iter);
            gtk_list_store_set(store, &iter,
                0, temp->processId,
                1, mutex_names[m],
                2, pcbTable[temp->processId].timeInBlockedQueue,
                -1);
            temp = temp->next;
        }
    }

    g_object_unref(store);
}




void update_memory_view() {
    GtkListStore *store = gtk_list_store_new(2, G_TYPE_INT, G_TYPE_STRING);
    gtk_tree_view_set_model(GTK_TREE_VIEW(memory_view), GTK_TREE_MODEL(store));

    GtkTreeIter iter;
    for (int i = 0; i < MEMORY_SIZE; i++) {
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter,
            0, i,
            1, memory[i] ? memory[i] : "",
            -1);
    }

    g_object_unref(store);
}




void on_step_clicked(GtkButton *button, gpointer user_data) {
    runScheduler();
    update_gui();

    
    bool all_finished = true;
    for (int i = 0; i < pcbCount; i++) {
        if (pcbTable[i].state != FINISHED) {
            all_finished = false;
            break;
        }
    }
    if (pendingCount > 0) all_finished = false;

    
    if (all_finished) {
        if (auto_run) {
            auto_run = FALSE;
            if (timeout_id) {
                g_source_remove(timeout_id);
                timeout_id = 0;
            }
        }

        append_log("All processes have finished. Simulation ended.");
        gtk_widget_set_sensitive(step_button, FALSE);
        gtk_widget_set_sensitive(auto_button, FALSE);
        gtk_widget_set_sensitive(start_button, FALSE);
    } else {
        append_log("One step executed.");
    }
}





void on_auto_clicked(GtkButton *button, gpointer user_data) {
    if (!auto_run) {
        auto_run = TRUE;
        timeout_id = g_timeout_add(1000, auto_execute, NULL);  
        append_log("Auto-run started.");
    } else {
        auto_run = FALSE;
        if (timeout_id) {
            g_source_remove(timeout_id);
            timeout_id = 0;
        }
        append_log("Auto-run stopped.");
    }
}


void on_add_process_clicked(GtkButton *button, gpointer user_data) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Select Process File",
        GTK_WINDOW(main_window),
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL,
        "_Open", GTK_RESPONSE_ACCEPT,
        NULL);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filepath = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        
        
        GtkWidget *arrival_dialog = gtk_dialog_new_with_buttons("Set Arrival Time",
            GTK_WINDOW(main_window),
            GTK_DIALOG_MODAL,
            "_OK", GTK_RESPONSE_OK,
            NULL);

        GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(arrival_dialog));
        GtkWidget *entry = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Enter arrival time (e.g. 0)");
        gtk_container_add(GTK_CONTAINER(content), entry);
        gtk_widget_show_all(arrival_dialog);

        int arrival_time = 0;
        if (gtk_dialog_run(GTK_DIALOG(arrival_dialog)) == GTK_RESPONSE_OK) {
            const char *entry_text = gtk_entry_get_text(GTK_ENTRY(entry));
            if (entry_text) arrival_time = atoi(entry_text);
        }

        gtk_widget_destroy(arrival_dialog);
        gtk_widget_destroy(dialog);

        // 🔧 Store the process for delayed creation
        strcpy(pendingProcesses[pendingCount].filepath, filepath);
        pendingProcesses[pendingCount].arrivalTime = arrival_time;
        pendingCount++;

        update_gui();
        append_log("New process added.");
        g_free(filepath);
    } else {
        gtk_widget_destroy(dialog);
    }
}


void on_reset_clicked(GtkButton *button, gpointer user_data) {
    resetSimulation();  // backend logic

    // Clear log
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(log_text_view));
    gtk_text_buffer_set_text(buffer, "", -1);

    // Reset labels
    gtk_label_set_text(GTK_LABEL(clock_label), "Clock Cycle: 0");
    gtk_label_set_text(GTK_LABEL(scheduler_label), "Scheduler: None");

    // Reset mutex labels
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[0]), "UserInput: Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[1]), "UserOutput: Unlocked");
    gtk_label_set_text(GTK_LABEL(mutex_status_labels[2]), "File: Unlocked");

    // Refresh views
    update_memory_view();
    update_ready_queue_view();
    update_blocked_queue_view();
    update_process_list_view();

    // Enable buttons again
    gtk_widget_set_sensitive(start_button, TRUE);
    gtk_widget_set_sensitive(step_button, TRUE);
    gtk_widget_set_sensitive(auto_button, TRUE);

    append_log("Simulation reset.");
}

void update_process_list_view(void) {
    GtkListStore *store;
    GtkTreeIter iter;

    store = gtk_list_store_new(5, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT);
    gtk_tree_view_set_model(GTK_TREE_VIEW(process_list), GTK_TREE_MODEL(store));

    for (int i = 0; i < pcbCount; i++) {
        char mem_bounds[32];
        sprintf(mem_bounds, "%d-%d", pcbTable[i].memoryStart, pcbTable[i].memoryEnd);

        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter,
            0, pcbTable[i].processId,
            1, getStateName(pcbTable[i].state),
            2, pcbTable[i].programCounter,
            3, mem_bounds,
            4, getPriorityFromLevel(pcbTable[i].currentQueueLevel),
            -1);
    }

    g_object_unref(store);
}

void on_scheduler_changed(GtkComboBoxText *combo, gpointer user_data) {
    const gchar *sched = gtk_combo_box_text_get_active_text(combo);
    if (g_strcmp0(sched, "Round Robin") == 0) {
        gtk_widget_show(quantum_entry);
        gtk_widget_show(quantum_label);
    } else {
        gtk_widget_hide(quantum_entry);
        gtk_widget_hide(quantum_label);
    }
}





void create_main_window() {
    main_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(main_window), "Scheduler Simulator");
    gtk_window_set_default_size(GTK_WINDOW(main_window), 1200, 800);

    GtkWidget *grid = gtk_grid_new();
    gtk_container_add(GTK_CONTAINER(main_window), grid);

    
    start_button = gtk_button_new_with_label("Start");
    step_button = gtk_button_new_with_label("Step");
    auto_button = gtk_button_new_with_label("Auto-Run");
    reset_button = gtk_button_new_with_label("Reset");

    GtkWidget *load_button = gtk_button_new_with_label("Add Process");
    gtk_grid_attach(GTK_GRID(grid), load_button, 0, 10, 1, 1);
    g_signal_connect(load_button, "clicked", G_CALLBACK(on_add_process_clicked), NULL);

    scheduler_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(scheduler_combo), NULL, "FCFS");
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(scheduler_combo), NULL, "Round Robin");
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(scheduler_combo), NULL, "MLFQ");

    quantum_label = gtk_label_new("Quantum:");
    quantum_entry = gtk_entry_new();

    clock_label = gtk_label_new("Clock Cycle: 0");
    scheduler_label = gtk_label_new("Scheduler: None");
    total_processes_label = gtk_label_new("Total Processes: 0");

    GtkWidget *ready_queue_label = gtk_label_new("🟩 Ready Queue");
    GtkWidget *blocked_queue_label = gtk_label_new("🟥 Blocked Queue (Waiting on Mutexes)");

    process_list = gtk_tree_view_new();
    GtkWidget *process_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(process_scroll), process_list);
    gtk_widget_set_size_request(process_scroll, 300, 200);

    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column;

    const char *headers[] = { "PID", "State", "PC", "Memory", "Priority" };
    for (int i = 0; i < 5; i++) {
        column = gtk_tree_view_column_new_with_attributes(headers[i], renderer, "text", i, NULL);
        gtk_tree_view_append_column(GTK_TREE_VIEW(process_list), column);
    }

    memory_view = gtk_tree_view_new();
    GtkWidget *memory_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(memory_scroll), memory_view);
    gtk_widget_set_size_request(memory_scroll, 300, 300);

    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes("Index", renderer, "text", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(memory_view), column);
    column = gtk_tree_view_column_new_with_attributes("Value", renderer, "text", 1, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(memory_view), column);

    mutex_status_labels[0] = gtk_label_new("UserInput: Unlocked");
    mutex_status_labels[1] = gtk_label_new("UserOutput: Unlocked");
    mutex_status_labels[2] = gtk_label_new("File: Unlocked");

    ready_queue_view = gtk_tree_view_new();
    GtkWidget *ready_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(ready_scroll), ready_queue_view);
    gtk_widget_set_size_request(ready_scroll, 300, 200);

    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes("PID", renderer, "text", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(ready_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("Priority", renderer, "text", 1, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(ready_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("State", renderer, "text", 2, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(ready_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("Time in Queue", renderer, "text", 3, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(ready_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("Queue Level", renderer, "text", 4, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(ready_queue_view), column);

    blocked_queue_view = gtk_tree_view_new();
    GtkWidget *blocked_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(blocked_scroll), blocked_queue_view);
    gtk_widget_set_size_request(blocked_scroll, 300, 200);

    column = gtk_tree_view_column_new_with_attributes("PID", renderer, "text", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(blocked_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("Resource", renderer, "text", 1, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(blocked_queue_view), column);
    column = gtk_tree_view_column_new_with_attributes("Time in Queue", renderer, "text", 2, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(blocked_queue_view), column);

    log_text_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(log_text_view), FALSE);
    GtkWidget *log_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(log_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(log_scroll), log_text_view);
    gtk_widget_set_size_request(log_scroll, 600, 200);

    gtk_grid_attach(GTK_GRID(grid), start_button, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), step_button, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), auto_button, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), reset_button, 3, 0, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), scheduler_combo, 0, 1, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), quantum_label, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), quantum_entry, 3, 1, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), clock_label, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), scheduler_label, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), total_processes_label, 2, 2, 2, 1);

    gtk_grid_attach(GTK_GRID(grid), process_scroll, 0, 3, 2, 2);
    gtk_grid_attach(GTK_GRID(grid), memory_scroll, 2, 3, 2, 2);

    gtk_grid_attach(GTK_GRID(grid), mutex_status_labels[0], 0, 5, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), mutex_status_labels[1], 1, 5, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), mutex_status_labels[2], 2, 5, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), ready_queue_label, 0, 6, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), blocked_queue_label, 2, 6, 2, 1);

    gtk_grid_attach(GTK_GRID(grid), ready_scroll, 0, 7, 2, 2);
    gtk_grid_attach(GTK_GRID(grid), blocked_scroll, 2, 7, 2, 2);

    gtk_grid_attach(GTK_GRID(grid), log_scroll, 0, 9, 4, 1);

    g_signal_connect(start_button, "clicked", G_CALLBACK(on_start_clicked), NULL);
    g_signal_connect(step_button, "clicked", G_CALLBACK(on_step_clicked), NULL);
    g_signal_connect(auto_button, "clicked", G_CALLBACK(on_auto_clicked), NULL);
    g_signal_connect(reset_button, "clicked", G_CALLBACK(on_reset_clicked), NULL);
    g_signal_connect(scheduler_combo, "changed", G_CALLBACK(on_scheduler_changed), NULL);
    g_signal_connect(main_window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    gtk_widget_hide(quantum_label);
    gtk_widget_hide(quantum_entry);

    gtk_widget_show_all(main_window);
}
