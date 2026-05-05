
// gui.h
#ifndef GUI_H
#define GUI_H

#include <gtk/gtk.h>


extern GtkWidget *main_window;
extern GtkWidget *start_button;
extern GtkWidget *step_button;
extern GtkWidget *auto_button;
extern GtkWidget *reset_button;
extern GtkWidget *scheduler_combo;
extern GtkWidget *quantum_entry;
extern GtkWidget *process_list;
extern GtkWidget *memory_grid;
extern GtkWidget *mutex_status_labels[3];
extern GtkWidget *log_text_view;
extern GtkWidget *clock_label;
extern GtkWidget *scheduler_label;
extern GtkWidget *ready_queue_view;
extern GtkWidget *blocked_queue_view;
extern GtkWidget *memory_view;
extern GtkWidget *quantum_label;




void create_main_window();
void update_gui();
void on_start_clicked(GtkButton *button, gpointer user_data);
void on_step_clicked(GtkButton *button, gpointer user_data);
void on_auto_clicked(GtkButton *button, gpointer user_data);
void on_reset_clicked(GtkButton *button, gpointer user_data);
void update_ready_queue_view();
void update_blocked_queue_view();
void update_memory_view(void);
void update_process_list_view(void);
void update_clock_label(void);
void update_mutex_labels(void);






char* show_input_dialog(const char* prompt_message);
void append_log(const char* message);


#endif 
