#include "mongoose.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static struct mg_http_serve_opts mg_http_serve_opts = { "." };

// ---------------- Estrutura de Produto ----------------
typedef struct {
    int id;
    char nome[50];
    float preco;
    int quantidade;
} Produto;

// ---------------- Estrutura AVL ----------------
typedef struct No {
    Produto p;
    struct No *esq, *dir;
    int altura;
} No;

No* raiz = NULL;
int ultimo_id = 0;

// ---------------- Fun��es auxiliares AVL ----------------
int altura(No* n) {
    return (n == NULL) ? 0 : n->altura;
}

int max(int a, int b) {
    return (a > b) ? a : b;
}

No* criarNo(Produto p) {
    No* novo = (No*) malloc(sizeof(No));
    novo->p = p;
    novo->esq = novo->dir = NULL;
    novo->altura = 1;
    return novo;
}

No* rotacaoDireita(No* y) {
    No* x = y->esq;
    No* T2 = x->dir;

    x->dir = y;
    y->esq = T2;

    y->altura = max(altura(y->esq), altura(y->dir)) + 1;
    x->altura = max(altura(x->esq), altura(x->dir)) + 1;

    return x;
}

No* rotacaoEsquerda(No* x) {
    No* y = x->dir;
    No* T2 = y->esq;

    y->esq = x;
    x->dir = T2;

    x->altura = max(altura(x->esq), altura(x->dir)) + 1;
    y->altura = max(altura(y->esq), altura(y->dir)) + 1;

    return y;
}

int balanceamento(No* n) {
    if (n == NULL) return 0;
    return altura(n->esq) - altura(n->dir);
}

// Insers�o AVL por nome do produto
No* inserir(No* raiz, Produto p) {
    if (raiz == NULL) return criarNo(p);

    if (strcmp(p.nome, raiz->p.nome) < 0)
        raiz->esq = inserir(raiz->esq, p);
    else if (strcmp(p.nome, raiz->p.nome) > 0)
        raiz->dir = inserir(raiz->dir, p);
    else
        return raiz;

    raiz->altura = 1 + max(altura(raiz->esq), altura(raiz->dir));
    int fb = balanceamento(raiz);

    if (fb > 1 && strcmp(p.nome, raiz->esq->p.nome) < 0)
        return rotacaoDireita(raiz);

    if (fb < -1 && strcmp(p.nome, raiz->dir->p.nome) > 0)
        return rotacaoEsquerda(raiz);

    if (fb > 1 && strcmp(p.nome, raiz->esq->p.nome) > 0) {
        raiz->esq = rotacaoEsquerda(raiz->esq);
        return rotacaoDireita(raiz);
    }

    if (fb < -1 && strcmp(p.nome, raiz->dir->p.nome) < 0) {
        raiz->dir = rotacaoDireita(raiz->dir);
        return rotacaoEsquerda(raiz);
    }

    return raiz;
}

// ---------------- Função para carregar CSV ----------------
void carregar_csv() {
    FILE *arquivo;
    char linha[200];  

    arquivo = fopen("produtos.csv", "r");  // abre sempre produtos.csv
    if (arquivo == NULL) {
        printf("Aviso: Não foi possível abrir produtos.csv\n");
        return;
    }

    while (fgets(linha, sizeof(linha), arquivo)) {
        Produto p;
        p.id = ++ultimo_id;

        // Espera CSV no formato: nome,preco,quantidade
        if (sscanf(linha, "%49[^,],%f,%d", p.nome, &p.preco, &p.quantidade) == 3) {
            raiz = inserir(raiz, p);
            printf("Produto carregado: %s | Preço: %.2f | Qtd: %d\n", 
                   p.nome, p.preco, p.quantidade);
        }
    }

    fclose(arquivo);
}

// ---------------- Função para salvar CSV ----------------
void salvar_csv(No* raiz, FILE* arquivo) {
    if (raiz == NULL) return;
    salvar_csv(raiz->esq, arquivo);
    fprintf(arquivo, "%s,%.2f,%d\n", raiz->p.nome, raiz->p.preco, raiz->p.quantidade);
    salvar_csv(raiz->dir, arquivo);
}

void salvar_todos_csv() {
    FILE *arquivo = fopen("produtos.csv", "w");
    if (arquivo == NULL) {
        printf("Erro ao salvar produtos.csv\n");
        return;
    }
    salvar_csv(raiz, arquivo);
    fclose(arquivo);
}

// ---------------- Percurso In-Order para JSON ----------------
void listar_produtos_json(No* raiz, struct mg_connection *c, int *contador) {
    if (raiz != NULL) {
        listar_produtos_json(raiz->esq, c, contador);
        mg_printf(c,
            "%s{\"id\":%d,\"nome\":\"%s\",\"preco\":%.2f,\"quantidade\":%d}",
            (*contador > 0 ? "," : ""),
            raiz->p.id, raiz->p.nome, raiz->p.preco, raiz->p.quantidade);
        (*contador)++;
        listar_produtos_json(raiz->dir, c, contador);
    }
}

// ---------------- Funções da API ----------------
void listar_produtos(struct mg_connection *c) {
    mg_printf(c, "HTTP/1.0 200 OK\r\nContent-Type: application/json\r\n\r\n[");
    int contador = 0;
    listar_produtos_json(raiz, c, &contador);
    mg_printf(c, "]");
}

void adicionar_produto(struct mg_connection *c, struct mg_http_message *hm) {
    Produto p;
    p.id = ++ultimo_id;
    float preco = 0.0;
    int quantidade = 0;

    char nome_str[50];

    
    // Find "nome": "<value>"
    char *nome_start = strstr(hm->body.buf, "\"nome\":\"");
    if (nome_start) {
        nome_start += strlen("\"nome\":\"");
        char *nome_end = strchr(nome_start, '\"');
        if (nome_end) {
            strncpy(nome_str, nome_start, nome_end - nome_start);
            nome_str[nome_end - nome_start] = '\0';
            strcpy(p.nome, nome_str);
        }
    }

    // Find "preco": <value>
    char *preco_start = strstr(hm->body.buf, "\"preco\":");
    if (preco_start) {
        preco_start += strlen("\"preco\":");
        preco = atof(preco_start);
    }

    // Find "quantidade": <value>
    char *quantidade_start = strstr(hm->body.buf, "\"quantidade\":");
    if (quantidade_start) {
        quantidade_start += strlen("\"quantidade\":");
        quantidade = atoi(quantidade_start);
    }

    // Check if all fields were found (simplified check)
    int campos = 0;
    if (strlen(p.nome) > 0) campos++;
    if (preco > 0) campos++; // Assuming preco > 0 is a valid check
    if (quantidade >= 0) campos++; // Assuming quantidade >= 0 is a valid check



    if (campos < 3) {
        mg_printf(c, "HTTP/1.0 400 Bad Request\r\nContent-Type: application/json\r\n\r\n");
        mg_printf(c, "{\"status\":\"erro\",\"message\":\"Campos obrigatórios ausentes!\"}");
        return;
    }

    p.preco = preco;
    p.quantidade = quantidade;

    raiz = inserir(raiz, p);
    salvar_todos_csv(); // salva o CSV após adicionar

    mg_printf(c,
        "HTTP/1.0 201 Created\r\nContent-Type: application/json\r\n\r\n"
        "{\"status\":\"ok\",\"message\":\"Produto adicionado!\"}");
}

// ---------------- Handler de Rotas ----------------
static void fn(struct mg_connection *c, int ev, void *ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *) ev_data;

        if (mg_match(hm->uri, mg_str("/produtos"), NULL)) {
            if (mg_strcmp(hm->method, mg_str("GET")) == 0) {
                listar_produtos(c);
            } else if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
                adicionar_produto(c, hm);
            } else {
                mg_http_reply(c, 405, "", "Método não permitido\n");
            }
        } else if (mg_match(hm->uri, mg_str("/"), NULL) || mg_match(hm->uri, mg_str("/index.html"), NULL)) {
            mg_http_serve_file(c, hm, "index.html", &mg_http_serve_opts);
        } else {
            mg_http_reply(c, 404, "", "Rota não encontrada\n");
        }
    }

}

// ---------------- Main ----------------
int main(void) {
    struct mg_mgr mgr;
    struct mg_connection *c;

    mg_mgr_init(&mgr);
    mg_log_set(MG_LL_DEBUG); 
    c = mg_http_listen(&mgr, "http://0.0.0.0:8080", fn, NULL);
    if (c == NULL) {
        printf("Erro ao iniciar servidor!\n");
        return 1;
    }

    // carregar produtos do CSV
    carregar_csv();

    printf("Servidor rodando em http://localhost:8080\n");
    for (;;) mg_mgr_poll(&mgr, 1000);

    mg_mgr_free(&mgr);
    return 0;
}