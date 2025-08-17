#include <stdio.h>      // Biblioteca padrão de entrada e saída (printf, fprintf, etc)
#include <stdlib.h>     // Funções utilitárias (atoi, exit, etc)
#include <string.h>     // Manipulação de strings (strlen, strncmp, etc)
#include <time.h>       // Funções para medir tempo (time, difftime, etc)
#include <winsock2.h>   // Biblioteca para sockets no Windows (Winsock)

#pragma comment(lib, "ws2_32.lib") // Necessário para linkar a biblioteca Winsock

// Definições de constantes usadas no cliente
#define SERVER_IP "127.0.0.1"   // Endereço IP do servidor (localhost)
#define SERVER_PORT 8080        // Porta que o servidor está escutando
#define BUFFER_SIZE 64          // Tamanho do buffer de mensagens
#define MAX_ATTEMPTS 3          // Número máximo de tentativas de reconexão

int main(int argc, char *argv[]) {
    // Verifica se o usuário passou o número correto de argumentos
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <quantidade_de_ids>\n", argv[0]);
        return 1; // Sai do programa com erro
    }

    // Converte o argumento para número inteiro
    const int total_requests = atoi(argv[1]);
    if (total_requests <= 0) {
        fprintf(stderr, "Quantidade deve ser positiva\n");
        return 1;
    }

    // Inicializa a biblioteca Winsock
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup falhou: %d\n", WSAGetLastError());
        return 1;
    }

    long long ids_received = 0;             // Contador de IDs recebidos com sucesso
    const time_t start_time = time(NULL);   // Marca o tempo inicial para cálculo de desempenho
    printf("Solicitando %d IDs do servidor...\n", total_requests);

    // Loop principal - pede IDs até atingir o número solicitado
    int i;
    for (i = 0; i < total_requests; i++) {
        SOCKET sock = INVALID_SOCKET;       // Socket do cliente
        struct sockaddr_in server;          // Estrutura com endereço do servidor
        int attempts = 0;                   // Número de tentativas de conexão

        // Tenta conectar ao servidor, com limite de tentativas
        while (attempts < MAX_ATTEMPTS) {
            sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (sock == INVALID_SOCKET) {
                attempts++;
                continue; // Tenta novamente se não conseguiu criar o socket
            }

            server.sin_family = AF_INET;               // IPv4
            server.sin_addr.s_addr = inet_addr(SERVER_IP); // Converte o IP para binário
            server.sin_port = htons(SERVER_PORT);      // Porta em formato de rede (big endian)

            // Tenta conectar
            if (connect(sock, (struct sockaddr *)&server, sizeof(server)) == 0) {
                break; // Conexão estabelecida
            }

            // Se falhou, fecha o socket e tenta de novo
            closesocket(sock);
            sock = INVALID_SOCKET;
            attempts++;
        }

        // Se não conseguiu conectar após várias tentativas, encerra
        if (sock == INVALID_SOCKET) {
            fprintf(stderr, "Falha ao conectar apos %d tentativas\n", MAX_ATTEMPTS);
            break;
        }

        // Envia pedido de ID para o servidor
        const char *msg = "GET_ID";
        send(sock, msg, strlen(msg), 0);

        // Recebe resposta do servidor
        char buffer[BUFFER_SIZE];
        memset(buffer, 0, sizeof(buffer)); // Zera o buffer
        const int bytes_received = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (bytes_received > 0) {
            buffer[bytes_received] = '\0'; // Garante que seja uma string válida

            // Se o servidor respondeu "ID:algum_valor"
            if (strncmp(buffer, "ID:", 3) == 0) {
                ids_received++;
                // printf("Recebido %s\n", buffer); // (opcional: mostrar ID recebido)
            }
            // Se o servidor respondeu "END", significa que não há mais IDs disponíveis
            else if (strncmp(buffer, "END", 3) == 0) {
                printf("Servidor informou fim de IDs.\n");
                closesocket(sock);
                break;
            }

        } else {
            fprintf(stderr, "Erro ao receber resposta do servidor\n");
        }

        closesocket(sock); // Fecha o socket após cada pedido
    }

    // Calcula estatísticas de desempenho
    const time_t end_time = time(NULL);
    const double elapsed = difftime(end_time, start_time);
    printf("Recebidos %lld IDs em %.2f segundos (%.2f IDs/seg)\n",
           ids_received, elapsed, ids_received / (elapsed > 0 ? elapsed : 1));

    WSACleanup(); // Encerra o uso da biblioteca Winsock
    return 0;
}

