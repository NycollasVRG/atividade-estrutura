#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <winsock2.h>   // Biblioteca para usar sockets no Windows

#pragma comment(lib, "ws2_32.lib") // Linka automaticamente a biblioteca Winsock

// Estrutura de nó para a fila de IDs
typedef struct Node {
    int id;
    struct Node* next;
} Node;

// Ponteiros e variáveis globais para gerenciar a fila
Node* head = NULL;       // Início da fila
Node* tail = NULL;       // Fim da fila
long long count = 0;     // Quantidade de IDs atualmente na fila
long long delivered = 0; // Contador de quantos IDs já foram entregues
long long max_deliver = 0; // Limite máximo de IDs a entregar

// Função para inserir ID na fila
void enqueue(int id) {
    Node* new_node = (Node*)malloc(sizeof(Node));
    if (!new_node) { // Verifica se conseguiu alocar memória
        fprintf(stderr, "Falha ao alocar memoria\n");
        exit(1);
    }
    
    new_node->id = id;
    new_node->next = NULL;

    // Se a fila estiver vazia, novo nó será head e tail
    if (!tail) {
        head = tail = new_node;
    } else { 
        // Caso contrário, adiciona ao final da fila
        tail->next = new_node;
        tail = new_node;
    }
    count++;
}

// Função para remover ID da fila
int dequeue() {
    if (!head) return -1; // Se fila vazia, retorna -1

    Node* temp = head;
    int id = temp->id;  // Pega o ID do primeiro nó
    head = head->next;  // Avança o ponteiro da fila

    if (!head) tail = NULL; // Se a fila ficar vazia, tail também é NULL
    
    free(temp);  // Libera memória do nó removido
    count--;     // Diminui contador da fila
    return id;   // Retorna o ID removido
}

// Função para embaralhar um array (usando algoritmo Fisher-Yates)
void shuffle(int* array, long long n) {
    if (n <= 1) return;
    long long i;
    for (i = n - 1; i > 0; i--) {
        long long j = rand() % (i + 1);
        int temp = array[j];
        array[j] = array[i];
        array[i] = temp;
    }
}

// Função para inicializar o servidor na porta indicada
SOCKET init_server(int port) {
    WSADATA wsa;
    // Inicializa Winsock
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        fprintf(stderr, "Falha no WSAStartup\n");
        return INVALID_SOCKET;
    }

    // Cria o socket TCP
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "Falha ao criar socket\n");
        return INVALID_SOCKET;
    }

    // Configura endereço do servidor
    struct sockaddr_in server;
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY; // Aceita conexões de qualquer IP
    server.sin_port = htons(port);       // Define porta (em network byte order)

    // Faz o bind do socket na porta
    if (bind(sock, (struct sockaddr*)&server, sizeof(server)) == SOCKET_ERROR) {
        fprintf(stderr, "Falha no bind\n");
        closesocket(sock);
        return INVALID_SOCKET;
    }

    // Coloca o socket para "escutar" conexões
    listen(sock, SOMAXCONN);
    return sock;
}

// Função para liberar memória e encerrar o Winsock
void clean_up(SOCKET sock) {
    while (dequeue() != -1); // Esvazia fila
    closesocket(sock);       // Fecha socket
    WSACleanup();            // Encerra Winsock
}

int main(int argc, char** argv) {
    // O programa precisa de 2 argumentos: quantidade total de IDs e limite de entregas
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <quantidade_ids> <limite_entregas>\n", argv[0]);
        return 1;
    }

    long long n = atoll(argv[1]);    // Total de IDs a gerar
    max_deliver = atoll(argv[2]);    // Limite de entregas permitido

    // Verifica se valores são válidos
    if (n <= 0 || max_deliver <= 0) {
        fprintf(stderr, "Quantidade e limite devem ser positivos\n");
        return 1;
    }

    srand((unsigned)time(NULL)); // Semente do rand()
    printf("Inicializando fila com %lld IDs...\n", n);

    // Aloca array para IDs
    int* ids = (int*)malloc(n * sizeof(int));
    if (!ids) {
        fprintf(stderr, "Falha ao alocar IDs\n");
        return 1;
    }
long long i;
    // Preenche array com IDs de 1 até n
    for (i = 0; i < n; i++) {
        ids[i] = (int)(i + 1);
    }

    shuffle(ids, n); // Embaralha os IDs
    
    
	// Coloca todos IDs embaralhados na fila
    for (i = 0; i < n; i++) {
        enqueue(ids[i]);
    }
    free(ids); // Libera array auxiliar

    // Inicializa servidor na porta 8080
    SOCKET server = init_server(8080);
    if (server == INVALID_SOCKET) {
        clean_up(server);
        return 1;
    }

    printf("Servidor pronto na porta 8080\n");
    printf("Máximo de %lld IDs será entregue.\n", max_deliver);

    // Loop principal do servidor
    // Continua rodando enquanto ainda não entregou tudo e ainda há IDs na fila
    while (delivered < max_deliver && count > 0) {
        struct sockaddr_in client;
        int addrlen = sizeof(client);
        
        // Aceita conexão de cliente
        SOCKET client_sock = accept(server, (struct sockaddr*)&client, &addrlen);

        if (client_sock == INVALID_SOCKET) {
            fprintf(stderr, "Falha no accept\n");
            continue;
        }

        char buf[32];
        // Recebe mensagem do cliente
        int received = recv(client_sock, buf, sizeof(buf)-1, 0);

        if (received > 0) {
            buf[received] = '\0'; // Garante que é string válida

            // Se o cliente pedir "GET_ID"
            if (strcmp(buf, "GET_ID") == 0) {
                int id = dequeue();
                char response[32];

                // Se ainda houver IDs e não atingiu o limite
                if (id != -1 && delivered < max_deliver) {
                    sprintf(response, "ID:%d", id); // Monta resposta com o ID
                    delivered++; // Incrementa contador de entregues
                } else {
                    // Caso contrário, avisa que acabou
                    strcpy(response, "END");
                }
                // Envia resposta para cliente
                send(client_sock, response, strlen(response), 0);
            }
        }

        // Fecha conexão com o cliente
        closesocket(client_sock);
    }

    printf("Limite de %lld entregas atingido. Encerrando servidor.\n", max_deliver);

    // Libera fila e encerra Winsock
    clean_up(server);
    return 0;
}

