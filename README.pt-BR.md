# Jot

[English](README.md) · [Compilação e releases](docs/BUILD.md)

Editor de texto pessoal para Linux. Uma aba nova já é um rascunho. Pode colar um texto, fechar a janela e continuar de onde parou. Só é preciso escolher um arquivo ao salvar em disco.

![Jot com um rascunho e um arquivo JSON de exemplo](docs/jot.png)

## Instalar e atualizar

A partir da primeira [release estável](https://github.com/bergaminrafael/jot/releases), use o comando abaixo no Linux x86_64. A interface é em português brasileiro.

```bash
curl -fsSL https://github.com/bergaminrafael/jot/releases/latest/download/install.sh | bash
```

O script verifica o SHA-256 do pacote, testa a inicialização e instala o Jot em `~/.local/opt/jot`, com um atalho em `~/.local/bin/jot` e uma entrada no menu de aplicativos. Ele não usa sudo nem muda o editor padrão. Repita o comando para atualizar e reabra a janela.

Esse comando executa um script remoto. A verificação detecta downloads corrompidos, mas depende da confiança na própria release. Para ler o script antes de executar, escolher uma versão específica ou remover o programa, baixe o instalador.

```bash
curl -fsSLo install.sh https://github.com/bergaminrafael/jot/releases/latest/download/install.sh
less install.sh
bash install.sh --version v0.1.0
```

Para instalar **antes da primeira release**, baixe o artefato `jot-linux-x86_64` de uma execução confiável do GitHub Actions, extraia o ZIP e execute `bash install.sh --local` dentro da pasta extraída.

Para remover o app, execute `bash install.sh --uninstall`. A sessão e os rascunhos ficam preservados.

### Dependências

O pacote inclui o QScintilla modificado. Usa Qt 6.4 ou posterior, plugins de plataforma e SVG e OpenSSL 3 do sistema. Caso faltem dependências, escolha o comando da sua versão do Ubuntu.

```bash
# Ubuntu 24.04
sudo apt install libqt6widgets6t64 libqt6network6t64 libqt6svg6 libssl3t64 libpcre2-8-0 qt6-qpa-plugins qt6-wayland

# Ubuntu 26.04
sudo apt install libqt6widgets6 libqt6network6 qt6-svg-plugins libssl3t64 libpcre2-8-0 qt6-qpa-plugins qt6-wayland
```

## Usar

Execute `jot` ou `jot arquivo.json notas.txt`. Se a pasta `~/.local/bin` estiver fora do PATH, use `~/.local/bin/jot` ou abra pelo menu de aplicativos. Uma segunda invocação encaminha os arquivos à janela aberta. A interface usa Inter e JetBrains Mono quando disponíveis.

| Ação | Atalho |
| --- | --- |
| Novo rascunho, abrir arquivo | Ctrl+N, Ctrl+O |
| Renomear rascunho | F2 ou clique duplo na aba |
| Salvar em disco, salvar como | Ctrl+S, Ctrl+Shift+S |
| Alternar abas | Ctrl+Tab, Ctrl+Shift+Tab |
| Fechar a aba | Ctrl+W ou clique do meio |
| Fechar a janela mantendo a sessão | Ctrl+Q |
| Exibir abas na lateral | Ctrl+B |
| Alternar quebra visual | Alt+Z |
| Buscar, próxima ocorrência, anterior | Ctrl+F, F3, Shift+F3 |
| Adicionar ocorrência à seleção | Ctrl+D |
| Adicionar ou remover um cursor | Ctrl + clique ou Alt + clique |
| Selecionar em coluna | Ctrl + arrastar ou Alt + arrastar |
| Estender a coluna pelo teclado | Alt+Shift+↑ ou Alt+Shift+↓ |
| Selecionar por caractere em cada cursor | Shift+← ou Shift+→ |
| Selecionar até o fim ou início da palavra | Ctrl+Shift+→ ou Ctrl+Shift+← |
| Voltar ao cursor principal | Esc |
| Formatar objeto ou lista JSON | Ctrl+Shift+F |
| Ajustar fonte, restaurar tamanho | Ctrl+mais, Ctrl+menos, Ctrl+0 |

Com texto selecionado, digite aspas simples, aspas duplas, uma crase, `(`, `[` ou `{`. O Jot envolve cada seleção e mantém o texto interno selecionado. Ctrl+Z desfaz a operação inteira. Em um cursor sem seleção, o Jot insere apenas o caractere digitado.

Para colocar aspas na primeira palavra de várias linhas, posicione o cursor no início da primeira linha e estenda a coluna com Alt+Shift+↓. Pressione Ctrl+Shift+→ e digite `"`. Cada seleção termina no fim da palavra, mesmo com palavras de tamanhos diferentes. Sem Shift, Ctrl+→ continua avançando até o início da palavra seguinte.

O menu também compacta JSON, ordena linhas por bytes UTF-8 e remove duplicatas, preservando a primeira ocorrência. As operações de linha abrangem as linhas tocadas pela seleção ou o documento inteiro. O formatador preserva a ordem das chaves, chaves repetidas e a representação dos números. Cada transformação pode ser desfeita com Ctrl+Z.

No canto inferior direito, clique no nome da linguagem para escolher o realce. Além de texto simples, há C++, CSS, HTML, JavaScript, JSON, Lua, Markdown, Python, Shell, SQL, XML e YAML.

## Sessão e limites da versão 0.1

- Fechar a **janela** guarda abas, texto pendente, aba ativa, seleção principal e posição de leitura. Fechar uma **aba** com conteúdo pendente pede confirmação antes de descartar.
- O Jot guarda cópias em texto local sem criptografia, por padrão em `~/.local/state/jot/session/`. A pasta da sessão tem permissão 0700 e os arquivos 0600. Evite usar rascunhos para segredos.
- Após uma edição, um temporizador de 900 ms agenda a gravação em segundo plano. Fechar normalmente força uma última gravação. Uma interrupção pode perder o que ainda não foi gravado. A sessão não substitui um backup.
- Arquivos sem alterações são relidos do disco. Para arquivos modificados, só o comando de salvar grava no original. Uma divergência do hash pede confirmação. A substituição é atômica. Links físicos múltiplos, links quebrados e arquivos de outro proprietário exigem outro destino. ACLs e atributos estendidos podem ser perdidos.
- Abertura e gravação de arquivos UTF-8 até 256 MiB, sem bytes nulos. O BOM é preservado. O texto ocupa memória e cada documento modificado também gera uma cópia de recuperação. Acima de 8 MiB, arquivos novos abrem sem realce automático. Linhas muito longas, quebra visual e operações sobre muitas linhas podem aumentar o custo.
- Formatação de JSON limitada a 8 MiB por seleção ou documento. Comparação lado a lado e formatação de HTML e XML ficam para versões futuras.

## Desenvolvimento

O [guia de compilação](docs/BUILD.md) descreve o ambiente, os testes, a arquitetura e o processo de publicação. Para desenvolvimento local com Qt já instalado no Ubuntu 26.04, o script `./tools/ubuntu-deps` extrai as dependências de compilação na pasta `.deps` sem usar sudo. Depois execute `./tools/fast-qsci` e siga os passos do CMake no guia.

## Licença

Copyright © 2026 Rafael Bergamin. Distribuído sob a [GNU GPL versão 3 apenas](LICENSE), sem garantia. Consulte os [avisos de terceiros](THIRD_PARTY.md).
