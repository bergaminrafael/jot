# Jot

[English](README.md) · [Compilação e releases](docs/BUILD.md) · [Roadmap](ROADMAP.md)

Editor de texto pessoal para Linux. Uma aba nova já é um rascunho. Pode colar um texto, fechar a janela e continuar de onde parou. Só é preciso escolher um arquivo ao salvar em disco.

![Jot com um rascunho e um arquivo JSON de exemplo](docs/jot.png)

A imagem mostra a versão de desenvolvimento do Jot 0.1.1 com o tema [Rosé Pine](https://rosepinetheme.com/en/palette/).

## Instalar e atualizar

No **Linux x86_64**, use o comando abaixo para instalar a [versão estável mais recente](https://github.com/bergaminrafael/jot/releases/latest). A interface é em português brasileiro.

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

Para testar uma compilação do **GitHub Actions**, baixe o artefato `jot-linux-x86_64` de uma execução confiável, extraia o ZIP e execute `bash install.sh --local` dentro da pasta extraída.

Para remover o app, execute `bash install.sh --uninstall`. A sessão e os rascunhos ficam preservados.

### Dependências

O pacote inclui o QScintilla modificado. Usa Qt 6.4 ou posterior, plugins de plataforma e SVG e as bibliotecas OpenSSL 3 e PCRE2 do sistema. A comparação usa GNU diffutils. Caso faltem dependências, escolha o comando da sua versão do Ubuntu.

```bash
# Ubuntu 24.04
sudo apt install libqt6widgets6t64 libqt6network6t64 libqt6svg6 libssl3t64 libpcre2-8-0 diffutils qt6-qpa-plugins qt6-wayland

# Ubuntu 26.04
sudo apt install libqt6widgets6 libqt6network6 qt6-svg-plugins libssl3t64 libpcre2-8-0 diffutils qt6-qpa-plugins qt6-wayland
```

## Usar

Execute `jot` ou `jot arquivo.json notas.txt`. Se a pasta `~/.local/bin` estiver fora do PATH, use `~/.local/bin/jot` ou abra pelo menu de aplicativos. Uma segunda invocação encaminha os arquivos à janela aberta. A interface usa Inter e JetBrains Mono quando disponíveis.

**Menus e paleta de comandos · em desenvolvimento para a 0.1.1**

No rascunho vazio, comece a digitar ou clique em **Abrir arquivo** ou **Paleta de comandos**. O menu **Exibir** reúne a pasta atual, a quebra visual de linha e o tamanho da fonte.

Clique com o botão direito em uma aba para fechá-la ou renomear um rascunho. Ao renomear, confirme com Enter ou cancele com Esc. O nome da aba fica guardado na sessão. Para criar um arquivo em disco, use Ctrl+S.

Pressione `Ctrl+Shift+P` ou escolha **Paleta de comandos…** no menu. Busque por nome ou atalho. A ordem das palavras e os acentos são opcionais. Experimente `duplicadas linhas`, `formatar json`, `4 espacos` ou `diff` com outra aba aberta.

Use ↑ e ↓ para escolher, Enter para executar e Esc para voltar ao editor ou à busca. Também é possível clicar em um resultado. A paleta preserva a seleção para comandos que atuam sobre parte do texto.

| Ação | Atalho |
| --- | --- |
| Novo rascunho, abrir arquivo | Ctrl+N, Ctrl+O |
| Renomear rascunho | F2 ou clique duplo na aba |
| Salvar em disco, salvar como | Ctrl+S, Ctrl+Shift+S |
| Alternar abas | Ctrl+Tab, Ctrl+Shift+Tab |
| Fechar a aba | Ctrl+W ou clique do meio |
| Fechar a janela mantendo a sessão | Ctrl+Q |
| Exibir a pasta atual | Ctrl+B |
| Alternar quebra visual | Alt+Z |
| Buscar, próxima ocorrência, anterior | Ctrl+F, F3, Shift+F3 |
| Substituir, ir para linha | Ctrl+H, Ctrl+G |
| Copiar a seleção ou, se estiver vazia, a linha inteira | Ctrl+C |
| Duplicar linha ou seleção | Ctrl+Shift+D |
| Mover linhas | Alt+↑ ou Alt+↓ |
| Adicionar ocorrência à seleção | Ctrl+D |
| Adicionar ou remover um cursor | Ctrl + clique ou Alt + clique |
| Selecionar em coluna | Ctrl + arrastar ou Alt + arrastar |
| Estender a coluna pelo teclado | Alt+Shift+↑ ou Alt+Shift+↓ |
| Selecionar por caractere em cada cursor | Shift+← ou Shift+→ |
| Selecionar até o fim ou início da palavra | Ctrl+Shift+→ ou Ctrl+Shift+← |
| Voltar ao cursor principal | Esc |
| Formatar JSON, XML, HTML ou Python (Ruff) | Ctrl+Shift+F |
| Ajustar fonte, restaurar tamanho | Ctrl+mais, Ctrl+menos, Ctrl+0 |

Com texto selecionado, digite aspas simples, aspas duplas, uma crase, `(`, `[` ou `{`. O Jot envolve cada seleção e mantém o texto interno selecionado. Ctrl+Z desfaz a operação inteira. Em um cursor sem seleção, o Jot insere apenas o caractere digitado.

Para colocar aspas na primeira palavra de várias linhas, posicione o cursor no início da primeira linha e estenda a coluna com Alt+Shift+↓. Pressione Ctrl+Shift+→ e digite `"`. Cada seleção termina no fim da palavra, mesmo com palavras de tamanhos diferentes. Sem Shift, Ctrl+→ continua avançando até o início da palavra seguinte.

### Pasta atual

Ctrl+B mostra os arquivos da pasta da aba ativa. Clique em uma pasta para entrar ou em um arquivo para abrir. A seta para cima volta à pasta superior. Com a lista em foco, Enter abre o item e Backspace sobe um nível. Clique no nome da pasta para escolher outra. Arraste a divisória para ajustar a largura. Cada aba lembra se a barra estava aberta. Ao fechar a aba ativa e voltar a um rascunho, a barra recolhe. Ctrl+B permite reabrir a última pasta da janela.

Ctrl+G abre o campo **Ir para linha** acima do texto. Digite o número e pressione Enter para ir até a linha ou Esc para cancelar.

### Buscar e substituir

Ctrl+H abre os dois campos. Enter na busca seleciona a próxima ocorrência e Shift+Enter volta. Tab vai para a substituição. Enter nesse campo substitui a ocorrência selecionada e avança. Sem uma ocorrência selecionada, o primeiro Enter localiza uma. O botão **Todas** aplica a troca à aba inteira.

Use **Aa** para diferenciar maiúsculas e `.*` para expressões regulares PCRE2. No modo regex, busque `pedido-(\d+)` e substitua por `#$1` para transformar `pedido-42` em `#42`. Em modo literal, `$1` e barras invertidas são texto comum.

### Formatação e linhas

Na barra inferior, escolha **2 espaços** ou **4 espaços** para a aba atual. A escolha fica guardada na sessão e vale para a próxima indentação ou formatação. Alterar o seletor preserva o texto existente. O padrão é 4 em Python, C++ e SQL e 2 nas demais linguagens.

Ctrl+Shift+F formata a seleção ou a aba inteira. O Jot reconhece objetos e listas JSON, a linguagem HTML ou XML da aba e declarações como `<!doctype html>` e `<?xml`. Para fragmentos ambíguos, escolha **Formatar como** no menu. O JSON mantém a ordem das chaves, chaves repetidas e a representação dos números. O menu também permite compactá-lo.

Em Python, Ctrl+Shift+F chama o **Ruff** instalado no PATH ou em `~/.local/bin`. Também é possível usar **Formatar como → Python (Ruff)** em um rascunho. O Ruff é opcional. Ele recebe a aba inteira (até 8 MiB) pela entrada padrão e pode ampliar a seleção até a instrução completa. O Jot aplica o resultado na aba, com Ctrl+Z para desfazer. Use Ctrl+S para gravar em disco. A configuração do projeto vale para arquivos e os rascunhos usam o modo isolado do Ruff. Uma escolha explícita de espaços na barra inferior prevalece sobre a indentação do projeto.

O formatador de HTML e XML ajusta a indentação entre elementos. Preserva texto misto e blocos como `pre`, `script` e `style`. Pode manter trechos intactos e recusa alguns documentos, como HTML com fechamentos omitidos. Confira o resultado se o espaço entre elementos for significativo.

O menu **Linhas** ordena por bytes UTF-8 nos dois sentidos, inverte a ordem, remove duplicatas exatas mantendo a primeira, exclui linhas vazias ou só com espaços e limpa espaços finais. A operação abrange as linhas tocadas pela seleção ou a aba inteira. Em trechos com quebras mistas, prevalece o primeiro tipo de quebra. Ctrl+Z desfaz cada transformação em uma etapa.

### Comparação

Abra dois arquivos ou rascunhos. Na aba mais recente, escolha **Comparar com…** no menu e selecione a outra aba. À esquerda fica o texto escolhido e à direita, a aba ativa. A comparação inclui as edições ainda sem salvar. Em linhas modificadas, o Jot destaca os trechos que mudaram. Inclusões e remoções de linhas inteiras recebem destaque de ponta a ponta. Para limitar o custo em comparações grandes, várias mudanças na mesma linha podem aparecer em um único trecho. Use F7 e Shift+F7 para percorrer os blocos e Esc para fechar. A janela é somente leitura e compara o conteúdo em memória no momento da abertura. Requer GNU diffutils.

No canto inferior direito, clique no nome da linguagem para escolher o realce. Além de texto simples, há C++, CSS, HTML, JavaScript, JSON, Lua, Markdown, Python, Shell, SQL, XML e YAML.

## Sessão e limites da versão 0.1

- Fechar a **janela** guarda abas, texto pendente, aba ativa, seleção principal e posição de leitura. Fechar uma **aba** com conteúdo pendente pede confirmação antes de descartar.
- O Jot guarda cópias em texto local sem criptografia, por padrão em `~/.local/state/jot/session/`. A pasta da sessão tem permissão 0700 e os arquivos 0600. Evite usar rascunhos para segredos.
- Após uma edição, um temporizador de 900 ms agenda a gravação em segundo plano. Fechar normalmente força uma última gravação. Uma interrupção pode perder o que ainda não foi gravado. A sessão não substitui um backup.
- A cada segundo, o Jot verifica em segundo plano se os arquivos abertos mudaram. Use **Recarregar** para ler a versão em disco ou **Manter na aba** para preservar a cópia local na sessão. Se o arquivo desaparecer, use **Salvar como…** para escolher outro destino. Recarregar com edições pendentes exige confirmação.
- Ao restaurar a sessão, arquivos sem alterações são relidos do disco. Para arquivos modificados, só o comando de salvar grava no original. Uma divergência do hash pede confirmação. A substituição é atômica. Links físicos múltiplos, links quebrados e arquivos de outro proprietário exigem outro destino. ACLs e atributos estendidos podem ser perdidos.
- Abertura e gravação de arquivos UTF-8 até 256 MiB, sem bytes nulos. O BOM é preservado. O texto ocupa memória e cada documento modificado também gera uma cópia de recuperação. Acima de 8 MiB, arquivos novos abrem sem realce automático. Linhas muito longas, quebra visual e operações sobre muitas linhas podem aumentar o custo.
- Formatação de até 8 MiB por seleção ou documento, com saída de até 32 MiB. Para XML e HTML, até 500 mil elementos e 1.000 níveis. Operações de linha aceitam até 2 milhões de linhas por vez.
- Substituir tudo aceita até 32 MiB de entrada e a substituição tem limite de 64 MiB de saída. Expressões muito complexas podem atingir os limites do PCRE2.
- Comparação de até 8 MiB e 100 mil linhas por aba, com limite de 10 segundos para o GNU diff. Diferenças nas quebras de linha contam como alterações.

## Desenvolvimento

O [guia de compilação](docs/BUILD.md) descreve o ambiente, os testes, a arquitetura e o processo de publicação. Para desenvolvimento local com Qt já instalado no Ubuntu 26.04, o script `./tools/ubuntu-deps` extrai as dependências de compilação na pasta `.deps` sem usar sudo. Depois execute `./tools/fast-qsci` e siga os passos do CMake no guia.

## Licença

Copyright © 2026 Rafael Bergamin. Distribuído sob a [GNU GPL versão 3 apenas](LICENSE), sem garantia. Consulte os [avisos de terceiros](THIRD_PARTY.md).
