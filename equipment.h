#ifndef EQUIPMENT_H
#define EQUIPMENT_H

#define _POSIX_C_SOURCE 200809L

#include <sys/types.h>

#define DATABASE_FILE "equipment.dat"

typedef struct
{
   
    char name[40];
    char location[24];
    int equipment_id;
    int quantity;
} equipment_record;

off_t record_count(int fd);

void read_record(int fd, off_t index, equipment_record *record);

void write_record(int fd, off_t index, const equipment_record *record);

off_t find_record(int fd, int id, off_t *position);

void insert_record(int fd, int id);


void display_record(int fd, off_t index);

void update_record(int fd, off_t index);

void delete_record(int fd, off_t index);

void list_records(int fd);

#endif
