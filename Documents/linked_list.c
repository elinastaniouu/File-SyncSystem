#include <stdio.h>
#include <stdlib.h>

// Define the node structure
typedef struct Node {
    sync_info_mem_store *data;
    struct Node *next;
} Node;

// Add a node at the front
void add_to_front(Node **head, sync_info_mem_store* value) {
    Node *new_node = malloc(sizeof(Node));
    if (!new_node) {
        perror("malloc");
        exit(1);
    }
    new_node->data = value;
    new_node->next = *head;
    *head = new_node;
}

// Add a node at the end
void add_to_end(Node **head, sync_info_mem_store *value) {
    Node *new_node = malloc(sizeof(Node));
    if (!new_node) {
        perror("malloc");
        exit(1);
    }
    new_node->data = value;
    new_node->next = NULL;

    if (*head == NULL) {
        *head = new_node;
        return;
    }

    Node *current = *head;
    while (current->next != NULL) {
        current = current->next;
    }

    current->next = new_node;
}

// Search for a node by value
Node* search(Node *head, sync_info_mem_store* value) {
    while (head != NULL) {
        if (head->data == value)
            return head;
        head = head->next;
    }
    return NULL;
}

// Remove a node by value
int remove_node(Node **head, sync_info_mem_store* value) {
    if (*head == NULL)
        return 0;

    Node *current = *head;
    Node *prev = NULL;

    while (current != NULL) {
        if (current->data == value) {
            if (prev == NULL) {
                // removing the head
                *head = current->next;
            } else {
                prev->next = current->next;
            }
            free(current);
            return 1; // success
        }
        prev = current;
        current = current->next;
    }

    return 0; // not found
}

// Print the list
void print_list(Node *head) {
    while (head != NULL) {
        printf("%d -> ", head->data);
        head = head->next;
    }
    printf("NULL\n");
}

// Free the entire list
void free_list(Node *head) {
    while (head != NULL) {
        Node *tmp = head;
        head = head->next;
        free(tmp);
    }
}
