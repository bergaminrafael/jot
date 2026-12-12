# Jot

Editor de texto pessoal para Linux. Uma aba nova já é um rascunho. Pode colar um texto, fechar a janela e continuar de onde parou. Só é preciso escolher um arquivo ao salvar em disco.

![Jot com um rascunho e um arquivo JSON de exemplo](docs/jot.png)

## Usar

Com o projeto compilado, execute `./build/jot` ou `./build/jot arquivo.json notas.txt`. Uma segunda invocação encaminha os arquivos à janela aberta. A interface usa Inter e JetBrains Mono quando disponíveis.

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

## Compilar neste Ubuntu

A compilação usa C++17, CMake, Ninja, Qt 6 Widgets e Concurrent, QScintilla e OpenSSL 3. Os testes usam Qt Test e Python 3. Os scripts abaixo usam o APT para obter dependências na pasta local `.deps`, aproveitando o Qt de execução, os plugins SVG e o suporte a Wayland presentes no Ubuntu 26.04 desta máquina. Não exigem sudo.

```sh
./tools/ubuntu-deps
./tools/fast-qsci
cmake -S . -B build -G Ninja
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./build/jot
```

O segundo script compila uma cópia local do QScintilla 2.14.1 (GPLv3), obtida do Debian e verificada por SHA-256. A correção em [tools/qsci-offsets.patch](tools/qsci-offsets.patch) evita converter texto quando a acessibilidade está inativa e aproveita o índice UTF-32 de linhas para calcular posições quando está ativa. Sem esse passo a compilação usa a biblioteca empacotada, que pode tornar a edição lenta no fim de um arquivo grande.

O executável procura as bibliotecas dentro da pasta do projeto. Reconfigure e recompile se mudar o projeto de lugar. Não é um executável portátil.

## Verificar desempenho

```sh
cmake --build build --target jot_bench
QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME= QT_QPA_PLATFORMTHEME_QT6= ./build/jot_bench
```

O teste gera um log temporário de 100 MiB com linhas de 128 bytes. Mede a criação da janela, abertura até a primeira captura, navegação ao final com digitação de dois caracteres e gravação síncrona da sessão. O arquivo acabou de ser escrito e pode estar em cache. Esse teste não mede a interação com o compositor nem simula uma linha única de 100 MiB.
