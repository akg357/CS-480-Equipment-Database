#include "equipment.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// Stop on a file error so the menu doesn't keep using a bad file.
static void file_error(const char *operation)
{
    perror(operation);
    exit(EXIT_FAILURE);
}

// Use the file length to count the records.
off_t record_count(int fd)
{
    off_t bytes = lseek(fd, 0, SEEK_END);
    if (bytes == -1)
    {
        file_error("lseek");
    }
    if (bytes % sizeof(equipment_record) != 0)
    {
        fprintf(stderr, "equipment.dat ends with an incomplete record.\n");
        exit(EXIT_FAILURE);


    }
    return bytes / sizeof(equipment_record);
}

//index 0 starts at byte 0, index 1 starts just after the first record
static void seek_record(int fd, off_t index)
{
    off_t offset = index * (off_t)sizeof(equipment_record);
    if (lseek(fd, offset, SEEK_SET) == -1)
    {


        file_error("lseek");

    }
}

// read can give back part of a record. Pick up where it left off.
void read_record(int fd, off_t index, equipment_record *record)
{
    char *bytes = (char *)record;
    size_t done = 0;
    seek_record(fd, index);

    while (done < sizeof(*record))
    {
        ssize_t amount = read(fd, bytes + done, sizeof(*record) - done);
        if (amount < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            file_error("read");
        }
        if (amount == 0)
        {
            fprintf(stderr, "Reached the end before reading a whole record.\n");
            exit(EXIT_FAILURE);
        }
        done += amount;
    }
}

// Write one whole record at this index.
void write_record(int fd, off_t index, const equipment_record *record)

{
    const char *bytes = (const char *)record;
    size_t done = 0;
    seek_record(fd, index);

    while (done < sizeof(*record))
    {
        ssize_t amount = write(fd, bytes + done, sizeof(*record) - done);
        if (amount < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            file_error("write");
        }
        if (amount == 0)
        {
            fprintf(stderr, "Could not finish writing the record.\n");
            exit(EXIT_FAILURE);
        }
        done += amount;
    }
}

// Read through the newline even if the answer is too long.
// That keeps the extra characters out of the next menu choice.
static int read_line(const char *prompt, char *answer, size_t capacity)
{
    size_t length = 0;

    int too_long = 0;
    int ch;

    printf("%s", prompt);
    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != EOF)
    {
        if (length < capacity - 1)
        {
            answer[length++] = (char)ch;
        }
        else
        {
            too_long = 1;
        }
    }
    answer[length] = '\0';
    if (too_long)
    {
        puts("Input too long.");
        return 0;
    }
    if (length == 0 && ch != EOF)
    {
        puts("Please enter a value.");
    }
    return length > 0;
}

// Check the whole answer so something like 12abc can't pass as 12.
static int read_number(const char *prompt, int minimum, int *number)
{
    char answer[64];


    char *end;
    if (!read_line(prompt, answer, sizeof(answer)))
    {
        return 0;
    }

    errno = 0;
    long value = strtol(answer, &end, 10);
    if (end == answer)
    {
        puts("Enter a whole number.");
        return 0;
    }
    while (isspace((unsigned char)*end))
    {
        end++;
    }
    if (*end != '\0' || errno == ERANGE || value < minimum || value > INT_MAX)
    {
        printf("Enter a whole number from %d to %d.\n", minimum, INT_MAX);
        return 0;
    }
    *number = (int)value;
    return 1;
}

// insert and update ask for the same three fields
static int read_details(equipment_record *record)
{
    return read_line("Name: ", record->name, sizeof(record->name))


        && read_line("Location: ", record->location, sizeof(record->location))
        && read_number("Quantity: ", 0, &record->quantity);
}

// If the ID is missing, position tells insert where the new record belongs.
off_t find_record(int fd, int id, off_t *position)
{
    equipment_record record;
    off_t count = record_count(fd);
    for (off_t i = 0; i < count; i++)
    {
        read_record(fd, i, &record);
        if (record.equipment_id >= id)
        {
            *position = i;
            if (record.equipment_id == id)
            {
                return i;
            }
            return -1;
        }
    }
    *position = count;
    return -1;
}

void insert_record(int fd, int id)
{
    equipment_record new_record = {0};


    equipment_record temp;

    off_t position;
    if (find_record(fd, id, &position) != -1)
    {
        puts("That ID already exists.");
        return;
    }

    new_record.equipment_id = id;
    if (!read_details(&new_record))
    {
        return;
    }

    //start at the back so the next record doesn't get overwritten
    for (off_t i = record_count(fd); i > position; i--)
    {
        read_record(fd, i - 1, &temp);
        write_record(fd, i, &temp);
    }
    write_record(fd, position, &new_record);
    puts("Record inserted.");
}

// Print the same fields for a single lookup and for the full list.
void display_record(int fd, off_t index)
{
    equipment_record record;
    read_record(fd, index, &record);
    printf("ID %d | %.*s | %.*s | Quantity: %d\n", record.equipment_id,
           (int)sizeof(record.name), record.name,
           (int)sizeof(record.location), record.location, record.quantity);
}

void update_record(int fd, off_t index)
{
    equipment_record record;
    read_record(fd, index, &record);

    // Keep the ID and save only after all three answers are valid.
    if (read_details(&record))
    {
        write_record(fd, index, &record);
        puts("Record updated.");
    }
}

void delete_record(int fd, off_t index)
{
    equipment_record temp;

    off_t count = record_count(fd);


    // move each following record into the spot on its left
    for (off_t i = index + 1; i < count; i++)
    {
        read_record(fd, i, &temp);



        write_record(fd, i - 1, &temp);
    }

    // Drop the old last slot, even when we deleted the only record.
    if (ftruncate(fd, (count - 1) * (off_t)sizeof(temp)) == -1)

    {
        file_error("ftruncate");
    }
    puts("Record deleted.");
}

// The file is already in ID order, so just read from front to back.
void list_records(int fd)
{
    off_t count = record_count(fd);

    if (count == 0)

    {
        puts("The database is empty.");
    }
    for (off_t i = 0; i < count; i++)
    {
        display_record(fd, i);
    }
}

int main(void)

{
    // O_CREAT lets the first run start empty and later runs keep their records.
    int fd = open(DATABASE_FILE, O_RDWR | O_CREAT, 0644);

    if (fd == -1)
    {
        file_error("open");
    }
    record_count(fd);
    printf("Record size: %zu bytes\n", sizeof(equipment_record));

    while (!feof(stdin) && !ferror(stdin))
    {
        int choice;
        int id;
        off_t position;
        puts("\n1. Insert   2. Display   3. Update   4. Delete   5. List   6. Quit");
        if (!read_number("Choice: ", 1, &choice))
        {
            continue;
        }

        if (choice == 6)
        {
            break;

        }
        if (choice == 5)

        {
            list_records(fd);
            continue;
        }
        if (choice > 6)
        {

            
            puts("Choose a number from 1 to 6.");
            continue;
        }
        if (!read_number("Equipment ID: ", 1, &id))
        {
            continue;
        }
        if (choice == 1)
        {
            insert_record(fd, id);
            continue;
        }

        // Display, update and delete all need an existing record.
        if (find_record(fd, id, &position) == -1)
        {
            puts("Equipment ID not found.");
            continue;
        }
        switch (choice)
        {
            case 2:
                display_record(fd, position);
                break;
            case 3:
                update_record(fd, position);
                break;
            case 4:
                delete_record(fd, position);
                break;
        }
    }
    if (close(fd) == -1)
    {
        file_error("close");
    }
    return 0;
}
