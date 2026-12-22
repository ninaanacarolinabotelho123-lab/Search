# PS2 Search — projeto inicial

Este pacote é a base de um aplicativo homebrew para PlayStation 2.

## Importante: o que está e o que não está pronto

- `main.c` e `Makefile`: estrutura mínima para gerar `PS2SEARCH.ELF` com PS2SDK.
- `bridge/server.py`: serviço intermediário para pesquisas reais na web.
- `bridge/README.md`: configuração do serviço intermediário.

**Este pacote ainda não é o Google completo e não contém uma interface gráfica de TV, navegação por controle, pesquisa de imagens ou IA integradas ao ELF.** Essas partes exigem implementação e testes específicos no hardware/ambiente PS2. Não seria correto dizer que tudo isso já funciona só por compilar este arquivo.

## Compilar

1. Instale e configure o PS2SDK/ps2dev no computador.
2. Abra um terminal nesta pasta.
3. Execute:

```sh
make
```

O resultado esperado é `PS2SEARCH.ELF`.

Se o seu ambiente PS2SDK não tiver `Makefile.eeglobal` no caminho padrão, ajuste o include no Makefile conforme a instalação.

## Próxima etapa

Para a versão conectada, o PS2 precisa alcançar um computador/servidor na mesma rede. O servidor em `bridge/` faz a consulta à internet; não coloque chaves privadas de IA dentro do ELF.
