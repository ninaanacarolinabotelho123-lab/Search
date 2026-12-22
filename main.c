/*
 * PS2 Search — ponto de entrada inicial
 * Compilável como homebrew básico com PS2SDK.
 *
 * Esta versão é somente o esqueleto de inicialização.
 * A interface gráfica, suporte ao controle, rede PS2 e integração
 * com a ponte web ainda precisam ser implementados e testados.
 */
#include <tamtypes.h>
#include <kernel.h>
#include <stdio.h>

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    printf("\n");
    printf("====================================\n");
    printf("             PS2 SEARCH             \n");
    printf("====================================\n");
    printf("\n");
    printf("Projeto inicial carregado.\n");
    printf("Build homebrew PS2SDK.\n");
    printf("\n");
    printf("Esta compilacao ainda nao possui\n");
    printf("interface de TV nem pesquisa online.\n");
    printf("\n");

    SleepThread();
    return 0;
}
