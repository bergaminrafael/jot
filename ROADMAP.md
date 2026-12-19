# Roadmap do Jot

O Jot é um editor de texto leve para Linux. A prioridade é abrir arquivos grandes, trabalhar com texto e dados e retomar rascunhos sem precisar salvar cada um em disco.

A [versão mais recente](https://github.com/bergaminrafael/jot/releases/latest) está disponível para Linux x86_64. A [0.1.1](https://github.com/bergaminrafael/jot/releases/tag/v0.1.1) trouxe a paleta de comandos, os menus revisados e o tema Rosé Pine. **A 0.1.2 corrige os diálogos e as fontes em desktops com tema GTK.** O próximo passo é a busca de abas e arquivos recentes com `Ctrl+P`.

Os itens marcados já foram verificados. Os atalhos dos recursos futuros são propostas. Para consultar o que já funciona, veja o [guia de uso](README.pt-BR.md).

## 0.1.0 — Confiabilidade e primeira publicação

- [x] Testar a recuperação de uma sessão gravada após encerrar o processo à força.
- [x] Detectar conflitos ao salvar um arquivo alterado em disco e pedir confirmação antes de sobrescrever.
- [x] Medir a abertura, a edição no fim e a gravação da sessão com um arquivo de 100 MiB.
- [x] Preparar o GitHub Actions e testar localmente a instalação, a atualização e a remoção com preservação dos rascunhos.
- [x] Revisar falhas e casos extremos ao abrir, salvar, fechar e recuperar abas. Cobrir interrupções durante a gravação da sessão.
- [x] Avisar quando um arquivo aberto mudar ou desaparecer no disco. Permitir recarregar ou manter o texto local sem descartar edições silenciosamente.
- [x] Revisar desempenho e consumo de memória com arquivos grandes, linhas longas e várias abas modificadas.
- [x] Publicar o repositório no GitHub, validar o [fluxo de publicação](https://github.com/bergaminrafael/jot/actions/runs/49386633252) e testar a instalação da versão `v0.1.0` por `curl | bash` a partir da release pública.

O [guia de compilação e publicação](docs/BUILD.md) descreve como reproduzir os testes e gerar os pacotes.

## 0.1.1 — Paleta de comandos e tema Rosé Pine

- [x] Abrir a paleta com `Ctrl+Shift+P`. Filtrar ações pelo nome, mostrar os atalhos e permitir navegar, executar e cancelar pelo teclado.
- [x] Compartilhar as ações entre paleta, menus e atalhos para que os três caminhos tenham o mesmo comportamento.
- [x] Revisar menus, diálogos e estados vazios após validar a paleta. Conferir que os comandos retirados do menu principal continuam acessíveis pela paleta e pelos atalhos.
- [x] Aplicar a variante principal do Rosé Pine à interface, ao realce de sintaxe e à comparação de arquivos.

## 0.1.2 — Correções visuais com tema GTK

- [x] Manter o título, o nome do arquivo e a ordem dos botões legíveis nos diálogos de confirmação, sem ícones herdados do sistema, inclusive com nomes longos.
- [x] Usar a mesma fonte em menus, botões, rótulos e listas quando o tema GTK do Qt aplica a fonte do sistema.
- [x] Repetir a suíte do editor com o tema GTK ativo sempre que houver uma sessão gráfica.

## 0.2.0 — Produtividade

- [ ] Buscar abas e arquivos recentes com `Ctrl+P`.
- [ ] Reabrir a última aba fechada com `Ctrl+Shift+T`.
- [ ] Destacar e contar as ocorrências da busca. Permitir substituir apenas dentro da seleção.
- [ ] Selecionar todas as ocorrências com `Ctrl+Shift+L`.
- [ ] Comentar e descomentar linhas com `Ctrl+/`.
- [ ] Oferecer a conversão entre maiúsculas e minúsculas pelo menu e pela paleta.
- [ ] Adicionar ordenação numérica e natural ao menu de linhas e à paleta.
- [ ] Dividir a área de edição em dois painéis com `Ctrl+\`.
- [ ] Marcar linhas com `Ctrl+F2` e navegar entre as marcações.

## 0.3.0 — Rascunhos como arquivos locais

- [ ] Guardar rascunhos como arquivos de texto comuns em uma pasta escolhida pelo usuário.
- [ ] Sugerir nomes a partir da primeira linha e buscar por título ou conteúdo.
- [ ] Permitir favoritar, arquivar e recuperar rascunhos descartados.
- [ ] Tratar alterações externas sem perder edições locais. A sincronização fica a cargo da ferramenta que o usuário escolher. Abas, posições de leitura e preferências permanecem locais.

## 0.4.0 — Personalização

- [ ] Oferecer temas claro e escuro e acompanhar o tema do sistema.
- [ ] Permitir escolher a fonte e personalizar atalhos.
- [ ] Configurar a indentação padrão por linguagem.
- [ ] Permitir configurar outros formatadores externos, seguindo a integração opcional com o Ruff.
- [ ] Oferecer abas verticais como alternativa às horizontais.

## 1.0.0 — Maturidade

- [ ] Abrir e salvar em outras codificações, incluindo Windows-1252 e ISO-8859-1.
- [ ] Reduzir o custo de trabalhar com arquivos muito grandes.
- [ ] Oferecer histórico local de versões.
- [ ] Aprimorar a comparação de arquivos com base no uso diário.
- [ ] Disponibilizar pacotes para mais distribuições Linux.

## Teste em outro ambiente · sem versão definida

- [ ] **[Testar a restauração da janela entre sessões](https://github.com/bergaminrafael/jot/issues/1)** em X11 e em um compositor Wayland diferente do Niri. Verificar tamanho, estado maximizado e posição após fechar e reabrir, inclusive ao desconectar um monitor. Registrar ambiente, versão do Qt e resultado. O [posicionamento no Wayland](https://doc.qt.io/qt-6/application-windows.html#wayland-peculiarities) depende do compositor. Este trabalho fica fora da 0.1.0.

## Limites do projeto

O foco é editar texto. Terminal integrado, gerenciamento de projetos, Git, LSP, autocompletar inteligente, marketplace de extensões e assistente de IA ficam fora do escopo. O Jot também dispensa contas e serviço próprio de sincronização.
