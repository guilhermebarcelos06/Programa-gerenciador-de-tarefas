#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

#define MAX_DESC 256
#define MAX_TASKS 100

typedef enum { PENDENTE, CONCLUIDA } Status;

typedef struct {
    int id;
    char descricao[MAX_DESC];
    Status status;
} Tarefa;

typedef struct {
    Tarefa tarefas[MAX_TASKS];
    int count;
    pthread_mutex_t lock;
} Gerenciador;

Gerenciador gerenciador;

void salvar_tarefas(const char *filename) {
    pthread_mutex_lock(&gerenciador.lock);
    FILE *f = fopen(filename, "w");
    if (!f) {
        perror("Erro ao abrir arquivo para salvar");
        pthread_mutex_unlock(&gerenciador.lock);
        return;
    }
    for (int i = 0; i < gerenciador.count; i++) {
        fprintf(f, "%d;%s;%d\n", gerenciador.tarefas[i].id, gerenciador.tarefas[i].descricao, gerenciador.tarefas[i].status);
    }
    fclose(f);
    pthread_mutex_unlock(&gerenciador.lock);
}

void carregar_tarefas(const char *filename) {
    pthread_mutex_lock(&gerenciador.lock);
    FILE *f = fopen(filename, "r");
    if (!f) {
        // Arquivo pode não existir na primeira execução
        pthread_mutex_unlock(&gerenciador.lock);
        return;
    }
    gerenciador.count = 0;
    char linha[512];
    while (fgets(linha, sizeof(linha), f)) {
        if (gerenciador.count >= MAX_TASKS) break;
        Tarefa *t = &gerenciador.tarefas[gerenciador.count];
        char *token = strtok(linha, ";");
        if (!token) continue;
        t->id = atoi(token);
        token = strtok(NULL, ";");
        if (!token) continue;
        strncpy(t->descricao, token, MAX_DESC);
        token = strtok(NULL, ";\n");
        if (!token) continue;
        t->status = (Status)atoi(token);
        gerenciador.count++;
    }
    fclose(f);
    pthread_mutex_unlock(&gerenciador.lock);
}

void listar_tarefas() {
    pthread_mutex_lock(&gerenciador.lock);
    printf("\nLista de Tarefas:\n");
    for (int i = 0; i < gerenciador.count; i++) {
        Tarefa *t = &gerenciador.tarefas[i];
        printf("ID: %d | %s | Status: %s\n", t->id, t->descricao, t->status == PENDENTE ? "Pendente" : "Concluída");
    }
    if (gerenciador.count == 0) {
        printf("Nenhuma tarefa cadastrada.\n");
    }
    pthread_mutex_unlock(&gerenciador.lock);
}

void adicionar_tarefa(const char *desc) {
    pthread_mutex_lock(&gerenciador.lock);
    if (gerenciador.count >= MAX_TASKS) {
        printf("Limite de tarefas atingido.\n");
        pthread_mutex_unlock(&gerenciador.lock);
        return;
    }
    Tarefa *t = &gerenciador.tarefas[gerenciador.count];
    t->id = gerenciador.count > 0 ? gerenciador.tarefas[gerenciador.count - 1].id + 1 : 1;
    strncpy(t->descricao, desc, MAX_DESC);
    t->descricao[MAX_DESC - 1] = '\0'; // garantir terminação
    t->status = PENDENTE;
    gerenciador.count++;
    pthread_mutex_unlock(&gerenciador.lock);
    printf("Tarefa adicionada com sucesso.\n");
}

void remover_tarefa(int id) {
    pthread_mutex_lock(&gerenciador.lock);
    int found = 0;
    for (int i = 0; i < gerenciador.count; i++) {
        if (gerenciador.tarefas[i].id == id) {
            found = 1;
            for (int j = i; j < gerenciador.count - 1; j++) {
                gerenciador.tarefas[j] = gerenciador.tarefas[j + 1];
            }
            gerenciador.count--;
            break;
        }
    }
    pthread_mutex_unlock(&gerenciador.lock);
    if (found) {
        printf("Tarefa removida.\n");
    } else {
        printf("Tarefa não encontrada.\n");
    }
}

void marcar_concluida(int id) {
    pthread_mutex_lock(&gerenciador.lock);
    int found = 0;
    for (int i = 0; i < gerenciador.count; i++) {
        if (gerenciador.tarefas[i].id == id) {
            gerenciador.tarefas[i].status = CONCLUIDA;
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&gerenciador.lock);
    if (found) {
        printf("Tarefa marcada como concluída.\n");
    } else {
        printf("Tarefa não encontrada.\n");
    }
}

void *executar_tarefa(void *arg) {
    int id = *(int *)arg;
    free(arg);
    printf("Thread iniciada para executar tarefa %d\n", id);
    sleep(2 + rand() % 4); // Simula tempo de execução
    marcar_concluida(id);
    printf("Tarefa %d concluída pela thread.\n", id);
    return NULL;
}

void executar_tarefas_pendentes() {
    pthread_mutex_lock(&gerenciador.lock);
    pthread_t threads[MAX_TASKS];
    int thread_count = 0;
    for (int i = 0; i < gerenciador.count; i++) {
        if (gerenciador.tarefas[i].status == PENDENTE) {
            int *id = malloc(sizeof(int));
            *id = gerenciador.tarefas[i].id;
            if (pthread_create(&threads[thread_count++], NULL, executar_tarefa, id) != 0) {
                perror("Erro ao criar thread");
                free(id);
            }
        }
    }
    pthread_mutex_unlock(&gerenciador.lock);

    for (int i = 0; i < thread_count; i++) {
        pthread_join(threads[i], NULL);
    }
    printf("Todas as tarefas pendentes foram executadas.\n");
}

void menu() {
    printf("\n--- Gerenciador de Tarefas ---\n");
    printf("1. Listar tarefas\n");
    printf("2. Adicionar tarefa\n");
    printf("3. Remover tarefa\n");
    printf("4. Marcar tarefa como concluída\n");
    printf("5. Executar tarefas pendentes (threads)\n");
    printf("6. Salvar tarefas\n");
    printf("7. Sair\n");
    printf("Escolha uma opção: ");
}

int main() {
    srand(time(NULL));
    gerenciador.count = 0;
    pthread_mutex_init(&gerenciador.lock, NULL);

    carregar_tarefas("tarefas.txt");

    int opcao;
    char buffer[512];
    do {
        menu();
        if (scanf("%d", &opcao) != 1) {
            while (getchar() != '\n'); // limpar buffer
            printf("Entrada inválida.\n");
            continue;
        }
        getchar(); // consumir \n
        switch (opcao) {
            case 1:
                listar_tarefas();
                break;
            case 2:
                printf("Digite a descrição da tarefa: ");
                if (fgets(buffer, sizeof(buffer), stdin)) {
                    buffer[strcspn(buffer, "\n")] = 0; // remover \n
                    adicionar_tarefa(buffer);
                }
                break;
            case 3:
                printf("Digite o ID da tarefa para remover: ");
                int id_remover;
                if (scanf("%d", &id_remover) == 1) {
                    remover_tarefa(id_remover);
                } else {
                    printf("ID inválido.\n");
                    while (getchar() != '\n');
                }
                break;
            case 4:
                printf("Digite o ID da tarefa para marcar como concluída: ");
                int id_concluir;
                if (scanf("%d", &id_concluir) == 1) {
                    marcar_concluida(id_concluir);
                } else {
                    printf("ID inválido.\n");
                    while (getchar() != '\n');
                }
                break;
            case 5:
                executar_tarefas_pendentes();
                break;
            case 6:
                salvar_tarefas("tarefas.txt");
                printf("Tarefas salvas.\n");
                break;
            case 7:
                salvar_tarefas("tarefas.txt");
                printf("Saindo...\n");
                break;
            default:
                printf("Opção inválida.\n");
        }
    } while (opcao != 7);

    pthread_mutex_destroy(&gerenciador.lock);
    return 0;
}
