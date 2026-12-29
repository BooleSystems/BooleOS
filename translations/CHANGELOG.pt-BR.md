<!-- entry-sha256: a6e9e399a04ab55c -->
# Registro de mudanças

Todas as mudanças relevantes do BooleOS estão documentadas neste arquivo, agrupadas
pela versão/fase em que saíram. O formato segue, de forma livre, o
[Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

Este arquivo foi reconstruído retroativamente a partir do `git log` (mensagens de
commit e diffs), cruzado com o que o `README.md` documentava em cada ponto da
história do projeto. Onde o histórico de commits não tem detalhe suficiente para
dizer exatamente o que mudou, isso é dito claramente em vez de ser chutado. Veja
o `PROGRESS.md` para a memória de decisões de arquitetura e dívida técnica que
este registro não repete.

**Uma nota sobre números de versão:** o banner de versão no próprio README do
projeto foi atualizado de forma inconsistente em alguns pontos, e nunca passou de
`v0.10.1`, mesmo com as Fases 11–13 concluídas depois, até a Fase 14 (abaixo),
que é a primeira desde a Fase 10 a de fato atualizar o banner (agora `v0.14.0`).
Essas inconsistências antigas são apontadas no próprio texto em vez de
"corrigidas" em silêncio, e `[0.11.0]`–`[0.13.0]` para as Fases 11–13 são uma
numeração deste registro (seguindo o padrão `Phase N → v0.N.0` que o projeto usou
até a Fase 10), não uma versão que tenha aparecido de verdade no repositório na
época.

<!-- entry-sha256: fd08bd75ca758e5e -->
## [1.0.0-rc.8] - 2026-12-29 - Fase 35: revisão do sétimo candidato a lançamento

O oitavo candidato a lançamento da 1.0, a partir de uma revisão do rc.7. Nenhuma das correções é de segurança, então não há um novo release 0.34. As chamadas de sistema, estruturas e códigos de erro do rc.7 não mudaram.

### Adicionado
- `CHANGELOG.md` em português, espanhol, chinês simplificado, hindi e francês, em `translations/`. Cada entrada é traduzida separadamente e carrega o hash do seu texto em inglês, então um release novo só precisa da própria entrada traduzida. O `release_checklist` falha quando uma entrada não tem tradução atualizada.
- Testes: `uefi_boot` abre o shell restrito do Safe Mode; `dir_loop` também confere um arquivo em loop, uma cadeia cortada e um diretório num cluster inválido; `shell_files` confere o `edit` num arquivo grande; o selftest confere dois streams no mesmo arquivo e uma escrita cortada por disco cheio.

### Alterado
- `kernel/version.h` é `1.0.0-rc.8`.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.7.

### Corrigido
- O shell restrito do Safe Mode (opção 5) reiniciava a máquina com console gráfico, o que inclui todo boot UEFI: a paginação era ligada enquanto a tela ainda era escrita no endereço físico. Com um framebuffer acima de 4 GB, o Safe Mode não mostrava nada; agora ele liga a paginação antes do menu.
- Com um arquivo aberto duas vezes, uma escrita que ficava dentro do último cluster não mudava o tamanho no outro descritor, e um append por ele escrevia por cima dos dados novos.
- Um erro de leitura do disco, ou uma cadeia FAT mais curta que o arquivo, era lido como fim de arquivo. O `read` agora retorna `EIO`, então o `cp` não dá mais como feita uma cópia cortada.
- Uma escrita num arquivo cuja cadeia FAT entra em loop escrevia por cima do próprio arquivo. Agora retorna `EIO` e não muda nada.
- Criar um arquivo num diretório com o primeiro cluster inválido escrevia na FAT e perdia clusters.
- O `edit` salvava os primeiros 4095 bytes de um arquivo maior, ou o que tinha lido antes de um erro, por cima do arquivo inteiro. Agora ele avisa e não salva.
- `fwrite`, `fflush` e `fclose` indicavam sucesso quando o disco enchia no meio de uma escrita.
- Um teclado PS/2 ficava mudo quando o firmware deixava a interrupção, a tradução para o set 1 ou o scanning desligados.
- Uma porta serial que nunca ficava pronta travava o boot na primeira linha.
- Uma tecla USB pressionada quando o dispositivo falhava ou era desconectado continuava repetindo.

<!-- entry-sha256: bd8d0dc9a8c0175a -->
## [1.0.0-rc.7] - 2026-12-26 - Fase 35: revisão do sexto candidato a lançamento

O sétimo candidato a lançamento da 1.0, a partir de uma revisão do rc.6. Inclui a correção da 0.34.7, uma correção de segurança no kernel: quem está em um candidato anterior deve atualizar; os detalhes vêm depois em um aviso de segurança. As chamadas de sistema, estruturas e códigos de erro do rc.6 não mudaram.

### Adicionado
- `README.md` e `ROADMAP.md` em português, espanhol, chinês simplificado, hindi e francês, em `translations/`, com links de idioma no README. O `CLAUDE.md` pede as traduções antes de qualquer push fora da `nightly`, e o `release_checklist` falha quando alguma está desatualizada.
- Caso de teste `dir_loop`: um diretório cuja cadeia FAT entra em loop.

### Alterado
- `kernel/version.h` é `1.0.0-rc.7`.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.6.
- Um diretório é lido até 65536 entradas, o limite do próprio FAT. Uma listagem pedida uma entrada após a outra continua da última em vez de percorrer o diretório de novo a cada vez.
- Uma máquina cujo PIT não gera interrupção para no boot com uma mensagem dizendo isso, em vez de parar em silêncio na primeira espera.
- USB: 50 ms de recuperação depois do reset de uma porta e 10 ms depois que um dispositivo recebe o endereço, e até três tentativas de endereçar um dispositivo.

### Corrigido
- Segurança: uma correção no kernel, na forma como um processo é criado (detalhes em um aviso posterior).
- Um diretório cuja cadeia de clusters entra em loop (disco danificado) não trava mais o `ls`; um nome não encontrado nele é erro de E/S, e nada é gravado nele.
- Um processo cujo matador termina antes do kill acabar não fica mais impedido de usar o disco.
- Um arquivo aberto registra o estado do disco de antes de ser procurado, então uma mudança feita durante a busca é percebida na próxima leitura.

<!-- entry-sha256: f0d59369703d2569 -->
## [1.0.0-rc.6] - 2026-12-26 - Fase 35: revisão do quinto candidato a lançamento

O sexto candidato a lançamento da 1.0, a partir de uma revisão do rc.5 e de revisões adicionais do candidato antes de ser lançado. Tem correções de segurança no kernel: quem está em um candidato anterior deve atualizar; os detalhes vêm depois em um aviso de segurança. As chamadas de sistema, estruturas e códigos de erro do rc.5 não mudaram.

### Alterado
- `kernel/version.h` é `1.0.0-rc.6`.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.5.
- Um `kill` espera enquanto o alvo está em `fork`, `exec`, `spawn`, uma escrita de arquivo inteiro, um rename, uma listagem de diretório, `pipe` ou uma reserva de memória, e o encerra assim que a chamada termina.
- São mantidos até 16 dispositivos USB (eram 4), então um dispositivo sem driver não deixa mais um teclado ou mouse de fora.
- O selftest tem 56 testes.

### Corrigido
- Segurança: correções no kernel, na forma como um processo é criado e encerrado e na forma como um arquivo aberto no disco é nomeado (detalhes em um aviso posterior).
- SATA (AHCI): um disco que para de responder é resetado (COMRESET), a porta é iniciada na ordem que a especificação pede, e as esperas são cronometradas em vez de contar leituras de registrador, então um comando lento não faz mais perder o disco. Um controlador ainda segurado pelo firmware é solicitado (handoff BIOS/SO).
- USB: um controlador xHCI com os registradores acima de 4 GB é usado.
- Uma leitura de um arquivo aberto que outro programa está reescrevendo naquele momento não pode mais devolver dados de um arquivo diferente.
- Mouse PS/2: a configuração dele não lê mais uma tecla pressionada como se fosse a configuração do controlador, e um mouse que falha ao iniciar é desligado; qualquer um dos dois podia deixar o teclado morto.

<!-- entry-sha256: 48b3f6675c0bdbc9 -->
## [1.0.0-rc.5] - 2026-12-23 - Fase 35: revisão do quarto candidato a lançamento

O quinto candidato a lançamento da 1.0, a partir de duas revisões do rc.4 (uma do ChatGPT, outra do Claude). Tem correções de segurança no kernel: quem está em um candidato anterior deve atualizar; os detalhes vêm depois em um aviso de segurança. Os números de chamadas de sistema, as estruturas e os códigos de erro do rc.4 não mudaram, exceto onde listado abaixo.

### Alterado
- `kernel/version.h` é `1.0.0-rc.5`.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.4.
- **Uma estrutura que o kernel apenas preenche** (`stat`, `dir_read`, `sysinfo`, `wait_status`) aceita qualquer tamanho desde o conhecido até 4096 bytes e não exige mais bytes zerados depois do fim: um programa compilado para uma 1.x posterior que passasse sua estrutura maior falhava aleatoriamente na 1.0 quando a pilha tinha lixo ali. O kernel escreve a parte conhecida e `size` volta como o número de bytes escritos (o `wait_status` devolvia o tamanho de quem chamou). Estruturas preenchidas pelo programa mantêm a regra antiga (docs/compatibility.md, R5).
- `kill` do shell do sistema por qualquer outro processo é `-EPERM` (era permitido). `kill` de um processo que ainda está sendo criado é `-ESRCH`, para todos menos o criador.
- O resultado de uma chamada de sistema trafega como um `uintptr_t` da largura do registrador na libnos (`nos_arch_syscall()`), então `nos_mem_reserve()` mantém o endereço inteiro em um port de 64 bits.
- docs/abi-review-1.0.md tem a revisão do rc.4 e o que foi decidido para cada questão: o que mudou, e o que fica como está e por quê; docs/compatibility.md R11 lista as regras registradas (FS e GS, descritores 0 a 2, transferências parciais, as listas de erros, as chamadas fora da promessa).

### Corrigido
- Segurança: correções no kernel, na forma como um processo é criado e encerrado, no lock do disco e no início de um novo programa (detalhes em um aviso posterior).

<!-- entry-sha256: a64190933422b042 -->
## [1.0.0-rc.4] - 2026-12-23 - Fase 35: uma correção no terceiro candidato a lançamento

O quarto candidato a lançamento da 1.0: mais uma correção no código de entrada do kernel, que o rc.3 tinha mudado. Os números de chamadas de sistema, as estruturas e os códigos de erro do rc.3 não mudaram. Tem uma correção de segurança: quem está no rc.3 deve atualizar; os detalhes vêm depois em um aviso de segurança.

Inclui as correções da 0.34.5 (branch de manutenção `release-0.34`, entrada abaixo).

### Alterado
- `kernel/version.h` é `1.0.0-rc.4`.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.3.
- O registro de mudanças traz os releases do branch de manutenção `release-0.34` (0.34.2 a 0.34.5) abaixo dos candidatos a lançamento, ordenados por versão, e cada candidato diz quais deles inclui. O CLAUDE.md tem a regra para os próximos.

### Corrigido
- Segurança: uma correção no código de entrada do kernel, na parte adicionada no rc.3 (detalhes em um aviso posterior).

<!-- entry-sha256: 6b5dbf8704d5972c -->
## [1.0.0-rc.3] - 2026-12-22 - Fase 35: revisão do segundo candidato a lançamento

O terceiro candidato a lançamento da 1.0, a partir de duas revisões do rc.2. Tem correções de segurança: quem está em um candidato anterior deve atualizar; os detalhes vêm depois em um aviso de segurança. Os números de chamadas de sistema e as estruturas do rc.2 não mudaram; três códigos de erro mudaram (abaixo).

Inclui as correções da 0.34.4 (branch de manutenção `release-0.34`, entrada abaixo).

### Alterado
- `kernel/version.h` é `1.0.0-rc.3`; selftest em 55 testes.
- `tools/prev/` guarda o snapshot da v1.0.0-rc.2.
- Uma chamada de pipe com todos os pipes em uso dá `-EAGAIN` (era `-ENOMEM`), `open` de um diretório dá `-EISDIR` (era `-ENOENT`), `write_file` em um arquivo do ramfs dá `-EROFS` (era `-EBADF`).
- O tamanho de uma estrutura da 1.0 continua aceito quando uma 1.x posterior acrescenta campos a ela (docs/compatibility.md, R5).
- O `errno.h` da biblioteca C define todos os `NOS_E*`.
- A biblioteca C tem `nos_debug_syscall_dirty()` para testes: uma chamada crua feita com DS/ES nulos e a flag de direção ligada.
- `fb_info_t` continua com 16 bytes sem campo de tamanho: mais informações sobre a tela viriam de uma nova chamada.

### Corrigido
- Segurança: correções no código de entrada do kernel e em condições de corrida entre processos (detalhes em um aviso posterior).
- `read` de um pipe retorna o que ele tem; esperava por mais quando exatamente um pedaço interno tinha sido escrito.
- `kill` espera o alvo sair de uma operação de sistema de arquivos, então um rename ou uma escrita nunca fica pela metade.
- Uma escrita de arquivo inteiro grava a nova cadeia de clusters no disco antes de a entrada de diretório apontar para ela; em um disco cheio o arquivo é esvaziado primeiro.
- O cache de escrita da unidade é descarregado depois de escritas cruas no disco e de uma formatação, e antes de reiniciar e desligar.
- Uma partição que passa do fim do disco é ignorada.
- `disk_io` e `disk_format` verificam de novo se há volume montado depois que seguram o disco.
- O setor de configuração de boot de um volume FAT16 só é usado quando está vazio ou é do próprio BooleOS.
- Teclas de mídia e outras não mapeadas e a tecla Pause não digitam nada; a soltura de uma tecla ou botão nunca é descartada por uma fila cheia; um pacote de mouse PS/2 recebido pela metade é descartado.
- Um slot reservado para um processo novo fica preso ao criador a partir do momento em que é pego.
- Uma expansão do heap que falha devolve suas páginas.
- Os casos de teste `fat32` e `installer` esperam 600 s pelo selftest no Bochs (a execução do `fat32` levava 300 s e estourava o tempo no CI).

<!-- entry-sha256: 2576828235ebc18d -->
## [1.0.0-rc.2] - 2026-12-21 - Fase 35: revisão do candidato a lançamento

Um segundo candidato a lançamento: a revisão do `rc.1` achou problemas de segurança de memória e de condição de corrida no kernel e algumas arestas na interface. Eles foram corrigidos aqui. A ABI ainda é a candidata da 1.0 e é congelada na `v1.0.0`.

Inclui as correções da 0.34.2 e da 0.34.3 (branch de manutenção `release-0.34`, entradas abaixo).

### Segurança
- Correções de segurança de memória e de ordenação no kernel: a tela, o heap, o sistema de arquivos FAT, o início e o fim de processos, `kill`, pipes, o instalador e as pilhas. Como o `SECURITY.md` pede para uma correção crítica, o código, a tag e a imagem saem juntos e a explicação vem alguns dias depois do release.

### Alterado
- **`SYS_MEMINFO` (7) e `nos_meminfo` saíram.** Já eram obsoletos: use `sysinfo`. O número nunca é reutilizado. `SYS_PAGEREF` continua como uma chamada de teste fora da promessa.
- **Uma regra única para o tamanho de uma estrutura** em toda chamada que tem uma: menor que a do kernel é `EINVAL`, maior só é aceita se os bytes extras forem zero (docs/compatibility.md, R5). `disk_info`, `disk_io`, `disk_format` e `icmp_echo` exigiam o tamanho exato.
- **Um erro novo, `EROFS` (30)**, para os arquivos da imagem de boot: uma escrita, `unlink` ou `rename` que antes dizia `EBADF` ou `ENOENT`.
- A pilha de kernel de um processo tem 8 KB, e a pilha de usuário tem uma página de guarda abaixo dela.
- `kernel/version.h` é `1.0.0-rc.2`; `tools/prev/` guarda o snapshot da v1.0.0-rc.1.

### Corrigido
- `boot_image` com tamanho 0 retorna 0. `wait` pelo pid do próprio chamador retorna `EINVAL` em vez de nunca retornar. `stat("/")` funciona sem disco. Um programa sem o foco do teclado não esvazia mais a fila de entrada do programa focado com o bit de flush. `chdir` e `rmdir` do mesmo diretório não podem se cruzar. O log de chamadas desconhecidas na porta serial para depois de 32 linhas. Uma unidade ATA morta é abandonada depois de uns 16 segundos, não de minutos.
- A nota do programa: uma chave de 32 ou mais dada duas vezes é recusada, a checagem da nota recusa um arquivo que não é um executável i386, e o ponto de entrada tem que estar dentro de um segmento carregado. `NOS_APP_INFO` é um global, então um segundo é erro de link, e um nome ou versão longo demais interrompe o build.
- O `release_checklist` ordena os candidatos a lançamento, então o `rc.1` conta como mais antigo que o `rc.2` quando ele verifica o snapshot do release anterior.
- Comentários e documentação errados: o limite de argumentos do `spawn`, os tamanhos da nota, o tamanho da pilha, os nomes do `getcwd`, uma mensagem de IRQ gate, o arquivo do tratador de page fault e onde o `make test` roda.

### Adicionado
- Um caso de selftest para o blit fora da tela, a regra de tamanho, `EROFS`, `wait` do próprio chamador e `boot_image` de tamanho 0, e três casos no teste de host do carregador ELF.

<!-- entry-sha256: 9dbe83b630376633 -->
## [1.0.0-rc.1] - 2026-12-14 - Fase 35: candidato a lançamento da ABI 1.0

Isto é um candidato a lançamento, não a 1.0. A interface entre programas e kernel foi definida como ABI 1.0, mas ainda pode mudar enquanto os candidatos são testados; ela é congelada na `v1.0.0`.

Inclui as correções da 0.34.1 (boot UEFI, entrada abaixo).

### Adicionado
- **DOOM pronto para rodar.** A imagem de boot leva o `freedoom1.wad`, a primeira fase do Freedoom 0.13.0, censurada (sem sangue, restos, cadáveres ou decorações gore) e reduzida para 5,7 MB, com a licença. `run doom` e o novo bloco DOOM do Raster iniciam o jogo, e um WAD no disco tem prioridade. O bloco pergunta qual WAD jogar quando há vários. Uma tela de carregamento mostra as teclas enquanto o arquivo do jogo é lido.
- **Uma demo para o site** (`tools/make_demo.sh`): o BooleOS sem o WAD pequeno, e um disco com o Freedoom censurado inteiro, Phase 1 e Phase 2, cortado em partes zstd que o v86 baixa conforme são lidas (docs/demo.md).
- **Novas chamadas de sistema:** `wait_status` (como um processo terminou), `stat` e `dir_read` (tipo e tamanho de arquivo, listagem de diretório como dados), `spawn` (um programa com argumento, entrada e saída em uma chamada só), `sysinfo` (memória em 64 bits) e `rename`, então o `mv` move arquivos e diretórios sem copiá-los (docs/syscalls.md).
- **Nomes longos de arquivo** em FAT16 e FAT32, de até 255 caracteres. Caminhos e nomes de programa vão até 255 bytes.
- **Um guia para escrever um app BooleOS** (docs/app-guide.md).
- Todo controlador USB (xHCI) é testado, então um teclado em um notebook com Thunderbolt é encontrado.
- O selftest em uma máquina sem disco utilizável pula os testes de arquivo e termina com uma lista do que falhou.

### Alterado
- **A ABI é a candidata da 1.0** (docs/abi-review-1.0.md): a nota do programa é obrigatória, e um programa compilado antes da 1.0 é recusado com "recompile it". `uptime` (6) e `ping` (37) foram removidos e os números ficam sem uso; `meminfo` é obsoleto.
- **Programas são `.bapp`** em vez de `.elf` (por dentro continua ELF). Uma pasta de aplicativo contém `I686.BAPP`.
- **A nota do programa é feita de entradas chave/valor**, com uma versão de ABI própria e nome, versão e requisitos opcionais; um programa que precisa de uma tela gráfica ou de SSE2 que a máquina não tem avisa isso em vez de falhar.
- **`run` espera o programa** e Ctrl+C o encerra; `run <program> &` deixa em segundo plano.
- **Arquivos grandes abrem muito mais rápido:** uma leitura não percorre mais a cadeia FAT desde o começo do arquivo.
- O `README.md` foi reescrito para quem é novo no projeto; o índice técnico é o `docs/README.md`.
- Vulnerabilidades são relatadas pelo relato privado de vulnerabilidades do GitHub, e uma correção crítica é lançada com código, tag e ISO juntos.

### Corrigido
- Chamadas de sistema retornam códigos de erro específicos onde retornavam -1 ou `EIO` (disco cheio, arquivo apagado ou fechado, pipe quebrado, nome longo demais, argumento longo demais, valores ruins de `gotoxy` ou `pci_find`). Um caminho maior que o limite é recusado em vez de cortado, o que podia agir sobre outro arquivo.
- Chamadas da libnos que descartavam o resultado do kernel agora o retornam.
- `exec_pipe` não mantém mais uma cópia da entrada aberta quando falha no meio.
- O kernel copia o bloco de informações do bootloader antes de a paginação começar. O GRUB pode deixá-lo acima de 8 MB, onde ler a linha de comando depois terminava em page fault no boot.
- O teste `uefi_boot` lê o menu do GRUB de um firmware com console largo (o OVMF do Fedora).

<!-- entry-sha256: 83d609bc4f96d763 -->
## [0.34.7] - 2026-12-26 - Correção de segurança [release-0.34]

Um sexto release de manutenção na linha 0.34: uma correção de segurança no kernel, a mesma da 1.0.0-rc.7, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Quem está na 0.34.6 deve atualizar; os detalhes da correção vêm depois em um aviso de segurança.

### Alterado
- `kernel/version.h` é `0.34.7`.

### Corrigido
- Segurança: uma correção no kernel, na forma como um processo é criado (detalhes em um aviso posterior).

<!-- entry-sha256: ed4055695f835279 -->
## [0.34.6] - 2026-12-26 - Correções de segurança [release-0.34]

Um quinto release de manutenção na linha 0.34: correções de segurança no kernel trazidas da 1.0.0-rc.5 e da 1.0.0-rc.6, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Quem está na 0.34.5 deve atualizar; os detalhes das correções vêm depois em um aviso de segurança.

### Alterado
- `kernel/version.h` é `0.34.6`.
- Um `kill` espera enquanto o alvo está em `fork`, `exec`, uma escrita de arquivo inteiro, uma listagem de diretório, `pipe`, uma reserva de memória ou uma operação de sistema de arquivos, e o encerra assim que a chamada termina. Um `kill` de um processo que ainda está sendo criado retorna "no such process".
- O selftest tem 53 testes.

### Corrigido
- Segurança: correções no kernel, na forma como um processo é criado e encerrado, nos arquivos abertos dele, no lock do disco, no início de um novo programa e na leitura de um arquivo que está sendo reescrito (detalhes em um aviso posterior).

<!-- entry-sha256: 1e605d66356a7b00 -->
## [0.34.5] - 2026-12-23 - Correções de segurança [release-0.34]

Um quarto release de manutenção na linha 0.34: mais uma correção no código de entrada do kernel, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Quem está na 0.34.4 deve atualizar; os detalhes da correção vêm depois em um aviso de segurança.

### Alterado
- `kernel/version.h` é `0.34.5`.

### Corrigido
- Segurança: uma correção no código de entrada do kernel, na parte adicionada na 0.34.4 (detalhes em um aviso posterior).

<!-- entry-sha256: 0e526c22368cbc91 -->
## [0.34.4] - 2026-12-22 - Correções de segurança [release-0.34]

Um terceiro release de manutenção na linha 0.34: correções de segurança no código de entrada do kernel e em condições de corrida entre processos, trazidas da linha 1.0, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Quem está em um release 0.34 anterior deve atualizar; os detalhes das correções vêm depois em um aviso de segurança.

### Alterado
- `kernel/version.h` é `0.34.4`; selftest em 52 testes.
- A biblioteca C tem `nos_debug_syscall_dirty()` para testes: uma chamada crua feita com DS/ES nulos e a flag de direção ligada.
- Bateria de testes: o caso `fat32` espera até 600 s (eram 300 s) pelo selftest no disco FAT32, que leva uns 5 minutos no Bochs em um runner de CI.

### Corrigido
- Segurança: correções no código de entrada do kernel e em condições de corrida entre processos (detalhes em um aviso posterior).
- Um slot reservado para um processo novo fica preso ao criador a partir do momento em que é pego.
- `disk_io` e `disk_format` verificam de novo se há volume montado depois que seguram o disco.
- `fork()` copia a tabela de arquivos e conta as pontas dos pipes com as interrupções desligadas até o filho estar pronto.

<!-- entry-sha256: c741d6521b4acb10 -->
## [0.34.3] - 2026-12-22 - Correções de segurança [release-0.34]

Um segundo release de manutenção na linha 0.34: mais correções de condição de corrida e de segurança de memória no kernel, trazidas da linha 1.0, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Os detalhes das correções vêm depois em um aviso de segurança.

### Corrigido
- `fork()` só torna o filho executável depois que os arquivos dele foram copiados, então o timer não pode mais rodar um filho com a tabela de arquivos do dono anterior do slot.
- Um programa morto dentro de uma chamada de disco não deixa mais o disco marcado como ocupado, e o `kill` só encerra um processo se o slot dele ainda tem o pid que foi procurado (fechar os arquivos da vítima pode dormir, e o slot pode ser reusado nesse meio-tempo).
- O slot de um processo só é liberado depois que os drivers de disco, sistema de arquivos e pipes soltaram os ponteiros para ele, então um processo novo não pode herdar o lock ou a entrada de espera de um morto.
- Um pipe com vários leitores ou escritores acorda todos; um processo que morreu esperando em um pipe não fica mais registrado nele.
- Desmapear uma página de usuário limpa a entrada da tabela de páginas antes de o quadro voltar para o pool, com as interrupções desligadas; um descritor de arquivo relê o primeiro cluster e o tamanho do arquivo quando outro descritor o reescreveu ou truncou, em vez de seguir uma cadeia de clusters liberada.
- A entrada de chamada de sistema roda com as interrupções desligadas até a chamada ter lido seus registradores salvos, para que a chamada de outro processo não os substitua no meio.

### Alterado
- `kernel/version.h` é `0.34.3`.
- Bateria de testes: o caso `installer` espera até 600 s (eram 300 s) pela instalação e pelo selftest do sistema instalado, que levam uns 5 minutos no Bochs em um runner de CI.

<!-- entry-sha256: ce64a84cdb13e3af -->
## [0.34.2] - 2026-12-21 - Correções de segurança [release-0.34]

Um release de manutenção na linha 0.34: correções de segurança de memória e de condição de corrida no kernel, trazidas da linha 1.0, sem mudança na ABI de chamadas de sistema e sem recurso novo. Programas compilados para a 0.34 rodam sem alteração. Quem está na 0.34.1 deve atualizar; os detalhes das correções vêm depois em um aviso de segurança.

### Corrigido
- As chamadas de desenho no framebuffer recortam cada retângulo e linha de pixels em aritmética de 64 bits, então uma linha ou retângulo que termina à esquerda ou acima da tela não desenha nada, e um modo de framebuffer em que o driver não consegue desenhar mantém o console de texto.
- O alocador de heap do kernel mantém a lista de blocos consistente quando o timer troca de processo dentro de uma chamada de sistema.
- Um volume FAT com setor de boot danificado ou hostil (tamanhos que estouram 32 bits, um tamanho de cluster que não é potência de dois) ou uma cadeia FAT danificada (um link para fora do volume, uma cadeia em loop) é recusado ou encerra a cadeia, em vez de ler ou escrever fora do volume ou da FAT em cache; um tamanho de arquivo perto de 4 GB não dá mais a volta no tamanho da leitura. Uma entrada do ramfs cujo offset mais tamanho dá a volta é tratada como corrompida.
- O argumento do `exec()` é passado direto para o novo processo em vez de passar por uma única variável global do kernel, então dois programas iniciados quase ao mesmo tempo não podem mais receber o argumento um do outro.
- Uma pilha de kernel tem 8 KB em vez de 4 KB, que uma cadeia de chamadas profunda do sistema de arquivos podia esgotar.

### Alterado
- `kernel/version.h` é `0.34.2`.
- O CI também roda no branch de manutenção `release-0.34`, com o gate de release.
- Bateria de testes: o leitor do menu UEFI aceita as posições de cursor de três dígitos do OVMF do Fedora (o caso `uefi_boot` falhava em um host com ele).

<!-- entry-sha256: ac404c4ff238c704 -->
## [0.34.1] - 2026-12-14 - Boot UEFI

### Adicionado
- Caso de teste `uefi_boot`: toda entrada do GRUB inicia sob firmware UEFI (OVMF) até uma tela com texto. A bateria pode iniciar qualquer caso sob UEFI (`Vm(uefi=True)`) e ler o menu UEFI do GRUB pela porta serial.

### Alterado
- `tools/prev/` guarda o snapshot da v0.34.0, então a entrada "previous release" do GRUB é a v0.34.0.

### Corrigido
- Tela preta depois do GRUB em máquinas UEFI (vista com a 0.34.0 em um notebook real): as entradas de modo texto, Safe Mode e release anterior pediam ao GRUB o modo texto VGA, que o UEFI não tem, então o kernel escrevia em uma tela que nada mostrava. Sob UEFI elas agora mantêm o framebuffer do GRUB e o kernel desenha o console de texto nele.
- Um framebuffer acima de 4 GB, que o firmware UEFI de máquinas mais novas pode dar, era recusado e o kernel voltava para o modo texto VGA (preto sob UEFI). Agora ele é mapeado com páginas PSE-36 de 4 MB (`vmm_map_mmio64()`) quando a CPU tem PSE-36.
- Um ramfs grande que o GRUB carregava acima dos primeiros 8 MB (acontece sob UEFI) derrubava o boot com page fault na hora de montá-lo. O kernel agora lê o módulo pelo mapa direto da RAM, ou pela janela de dispositivos além dele.

<!-- entry-sha256: f7e0f26b0271ce44 -->
## [0.34.0] - 2026-12-13 - Fase 34: o port do DOOM

### Adicionado
- DOOM (docs/doom.md): `run doom`, a engine doomgeneric (GPL-2.0-or-later) com uma camada de máquina do BooleOS escrita sobre a libnos. Nenhum dado do jogo vem junto: você traz o `doom1.wad` ou o Freedoom. Novo caso `doom`; o `portable_build` também compila o port para x86-64.
- Uma biblioteca C para programas (MIT): `<stdio.h>` com `FILE`, `<stdlib.h>` com `malloc`, `<string.h>`, `<ctype.h>`, `<errno.h>` e mais alguns, em `libnosc.a`; `printf` aceita `%f` (docs/sdk.md "The C library").
- Chamadas de sistema `SYS_MEM_RESERVE` (50): um bloco de memória zerada por programa, de até 64 MB, e `SYS_SLEEP` (51): para o chamador por pelo menos N milissegundos. `nos_mem_reserve()` e `nos_sleep()` na libnos; ABI de syscall 0.34.
- Selftest com 51 testes; o `abicheck` exercita as novas chamadas e a biblioteca C, e o build da 0.34 dele está guardado em `tools/compat/0.34/`.

### Alterado
- Enquanto um programa está com a tela, só ele lê o teclado; antes, o shell que iniciava um programa gráfico com `run` também lia as teclas dele.
- `tools/prev/` guarda o snapshot da v0.33.0, então a entrada "previous release" do GRUB é a v0.33.0.

### Corrigido
- Um ramfs com mais de uns 650 KB era corrompido no boot: o GRUB o carregava logo depois do kernel, por baixo da IDT e do bitmap do alocador de páginas, que então sobrescrevia o final dele. A imagem do kernel agora reserva a memória até 4 MB, então os módulos são carregados acima dela.
- Bateria de testes: o Bochs podia abortar na partida ("buffer overflow detected" na thread do mixer de som, em hosts sem placa de som), então agora recebe drivers de som falsos; uma tela que não muda não estoura mais o tempo do driver; os testes `safemode` e `prev_release` no Bochs não perdem mais o menu do GRUB (o Bochs pode gastar a contagem de 3 s entre duas leituras de tela, então esses dois iniciam uma cópia da ISO cujo menu espera uma tecla, e dão 90 s para ele aparecer); o Bochs ganha 90 s para abrir a tela; o teste `framebuffer` espera o banner de crash ser desenhado antes de comparar pixels; o teste `raster` aperta Esc de novo se o `inputmon` perdeu o primeiro enquanto iniciava; o teste `installer` não digita mais o próximo comando enquanto a instalação ainda está imprimindo; as VMs do Bochs agora iniciam uma de cada vez até cada tela estar escutando, porque duas iniciando juntas podiam pegar a mesma porta RFB e uma delas morria na partida (4 dos 100 boots do `stability` no CI).

<!-- entry-sha256: 0e0add35b56357df -->
## [0.33.0] - 2026-12-13 - Fase 33: a bateria de testes fora do QEMU

A bateria de testes automática também roda no Bochs, sem tela, ao lado do QEMU, e as primeiras execuções acharam dois bugs reais: uma interrupção espúria que derrubava o kernel e uma tela preta em uma placa de vídeo sem VBE. O VirtualBox fica para depois: precisa de virtualização por hardware que os hosts de teste não têm.

### Corrigido
- **Uma IRQ 7 ou 15 espúria derrubava o kernel.** O PIC 8259 levanta a linha de menor prioridade quando um pedido some antes de a CPU confirmá-lo; a IDT tinha gates só para as cinco linhas com driver, então uma IRQ 7 espúria caía em uma entrada vazia (#GP, código de erro 0x13B). Toda linha do PIC agora tem um stub de entrada e um gate (`arch/x86/isr.asm`, `arch/x86/idt.c`), e o `irq_handler()` lê o registrador in-service do PIC: uma 7 ou 15 espúria é contada em `g_spurious_irqs` e não recebe EOI (uma 15 espúria recebe só o do mestre). Achado pelo driver do Bochs, onde aconteceu logo depois que o mouse PS/2 subiu; um PC de verdade pode fazer o mesmo. Novo caso `spurious_irq` (docs/arch.md "Spurious interrupts").
- **Tela preta em uma VGA sem VBE.** O módulo de vídeo `vga` do GRUB respondia ao pedido de framebuffer 1024x768x32 do kernel com 640x480 em 16 cores; o kernel só desenha em framebuffer de 24 ou 32 bpp, então voltava para texto VGA em uma placa que estava em modo gráfico, e só a porta serial mostrava algo. O menu do GRUB (`tools/grub.cfg.in`) e o `core.img` do sistema instalado agora carregam os drivers de vídeo do GRUB sem o `vga`, então um PC assim fica em modo texto e o console de texto aparece. Achado pelo driver do Bochs; o `boot_ok` agora exige o banner do shell na tela.

### Adicionado
- **A bateria de testes no Bochs (Fase 33, docs/testing.md "Test drivers").** `tools/test/bochs_driver.py`: Bochs 2.7 com SeaBIOS e a VGA PCI dele sem VBE, COM1 em um arquivo, teclas como KeyEvents do RFB, a tela lida de volta dos pixels RFB contra a fonte da BIOS VGA, memória do convidado pelo depurador do Bochs. `run.py --driver bochs`, `make test DRIVER=bochs`, `make test-bochs`, `make test-stable DRIVER=bochs`. O que falta ao Bochs (AHCI, USB, QMP, o stub do gdb, captura de quadros) é relatado como SKIP com um motivo, nunca como PASS; um caso pode dizer em quais drivers roda (`DRIVERS`). `--driver virtualbox` é relatado como SKIP: o VirtualBox precisa de VT-x ou AMD-V, que os hosts de teste não têm.
- Job `bochs` no CI: `make test` no Bochs em todos os branches, `make test-stable DRIVER=bochs` na `stable`.
- Caso `driver_check`: um kernel Multiboot2 minúsculo (`tools/test/drivercheck/`) prova em cada driver que serial, tela e teclas funcionam, que um triple fault é relatado como falha e que um kernel mudo faz uma espera estourar o tempo.
- `tools/compat/0.33/`: o `abicheck` deste release, rodado pelo caso `compat` em todo kernel posterior.

### Alterado
- `kernel/version.h` é `0.33.0`, fase 33. A ABI dos programas continua 0.32: nenhuma chamada de sistema mudou.
- A bateria: uma VM cujo processo sumiu ou cujo QEMU relata um estado morto (`query-status`) falha a espera na hora em vez de estourar o tempo; `fat32` e `installer` colocam o disco no AHCI onde o driver tem e no IDE caso contrário; o `stability` faz 100 boots sem USB no Bochs; o `prev_release` é SKIP no Bochs enquanto `tools/prev/` guardar um release mais antigo que a 0.33.0, já que esses kernels têm o crash da IRQ 7 espúria. O Bochs roda com `clock: sync=slowdown`, então um runner de CI lento não deixa mais a contagem do GRUB acabar antes de o menu ser lido, e um Bochs que morre na partida mostra o final do log na falha.
- A mensagem de boot da IDT agora diz `[3] IRQ gates (32-47)`.
- `tools/prev/` guarda o snapshot da v0.32.0 (kernel e ramfs compilados da árvore `v0.32.0` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.32.0.

<!-- entry-sha256: 5e22976e565662a6 -->
## [0.32.0] - 2026-12-12 - Fase 32: FAT32 e um instalador

O driver FAT lê e escreve FAT32 além de FAT16, acha o volume dentro de uma partição MBR, e um instalador coloca o BooleOS em um disco vazio que depois inicia sozinho, com GRUB e sem ISO.

### Adicionado
- **FAT32 (Fase 32-A, `docs/filesystem.md`).** O driver FAT (`kernel/fs/fat16.c`, nome mantido) monta FAT16 e FAT32, escolhidos pela contagem de clusters como diz a especificação FAT: entradas FAT de 28 bits, o diretório raiz como uma cadeia de clusters que cresce quando enche, a metade alta do primeiro cluster nas entradas de diretório, a contagem de livres e a dica de próximo livre do FSInfo mantidas em dia, e só os setores da FAT que mudaram são gravados de volta (antes, todo flush gravava a FAT inteira em todas as cópias). Em FAT32 o setor de configuração de boot vai para o setor 2, porque o setor 1 é o FSInfo. `tools/make_disk.sh` cria um disco FAT32 de 64 MB e um esparso de 3 GB; o novo caso `fat32` roda o selftest em FAT32, faz a raiz crescer, verifica a imagem com `fsck.vfat` e monta o volume de 3 GB. Discos FAT16 funcionam como antes.
- **Discos particionados (Fase 32-B, primeiro passo).** `kernel/fs/volume.c` acha o volume FAT: no setor 0 como antes (um "superfloppy"), ou, quando o setor 0 é uma MBR, na primeira partição FAT da tabela (tipos 0x04, 0x06, 0x0E, 0x0B, 0x0C) cujo primeiro setor é um setor de boot FAT. O driver FAT, o setor de configuração de boot e a tela de disco do Safe Mode contam a partir desse começo. `tools/make_disk.sh` cria um disco `fat32-mbr` (uma partição FAT32 no setor 2048, como o instalador vai fazer), e o caso `fat32` o inicia no AHCI, verifica o arquivo que ele grava com mtools e `fsck.vfat`, e verifica que a MBR e o espaço antes da partição ficam intocados.
- **O instalador (Fase 32-B, `docs/install.md`).** `run install` na ISO coloca o BooleOS em um disco vazio: o `boot.img` do GRUB na MBR com uma partição FAT32 ativa a partir do setor 2048, o `core.img` do GRUB (feito em tempo de build pelo `grub-mkimage`) no espaço antes dela, depois o kernel, a imagem do ramfs e o menu do GRUB no novo volume; o disco então inicia sozinho, sem ISO. Ele recusa um disco com volume montado ou com dados no setor 0 (`--force` apaga o segundo tipo). Novas chamadas de sistema 46 a 49 (`SYS_DISK_INFO`, `SYS_DISK_IO`, `SYS_DISK_FORMAT`, `SYS_BOOT_IMAGE`) com wrappers na libnos e estruturas de 64 bits em `kernel/disk_api.h`; o próprio kernel formata FAT32 (`kernel/fs/fat_format.c`). Novo caso `installer`: instala em um disco AHCI vazio, verifica com `fsck.vfat` e mtools, inicia sem CD e roda o selftest lá. Selftest com 49 testes: o novo verifica o `disk_info` e que E/S crua e formatação são recusadas com o volume montado.
- `tools/compat/0.32/`: o `abicheck` deste release, rodado pelo caso `compat` em todo kernel posterior.

### Alterado
- `kernel/version.h` é `0.32.0`, fase 32. A ABI dos programas em `kernel/abi_note.h` é 0.32, para as chamadas de sistema 46 a 49.
- `tools/prev/` guarda o snapshot da v0.31.0 (kernel e ramfs compilados da árvore `v0.31.0` em um worktree limpo), então a entrada "previous release" do GRUB na 0.32.0 é a v0.31.0.
- Os Makefiles do kernel e de `user/` rastreiam dependências de cabeçalhos (`-MMD -MP`): mudar um cabeçalho como `kernel/abi_note.h` agora recompila todo objeto que o inclui. Antes, um build incremental mantinha objetos velhos (um kernel ainda na ABI antiga com programas na nova se recusava a iniciar o shell); `make test` e `make test-stable` não eram afetados, já que compilam do zero.
- O SDK se chama Anode (`docs/sdk.md`, `README.md`); o `ROADMAP.md` planeja mudá-lo para um repositório próprio depois da 1.0, como um pacote com o cross-compiler, a libnos e o Balun.
- `ROADMAP.md`: nova Fase 35 entre o port do DOOM e a 1.0: uma revisão completa de toda chamada de sistema e estrutura antes de congelar a ABI (regras R1 a R13, erros, flags, tamanhos, prontidão para 64 bits, nomes, documentação), consertando o que o DOOM mostrar, o congelamento com os programas `compat` da 1.0 como a bateria que toda 1.x passa, um guia para escrever apps, e um candidato a lançamento (`v1.0.0-rc.N`) que o dono testa com DOOM antes de a `v1.0.0` receber a tag. `docs/compatibility.md` acompanha.
- `ROADMAP.md`: nova subfase 34-A0, a biblioteca C que a engine do DOOM precisa (stdio em arquivos, string, ctype, stdlib, `malloc` sobre a reserva da 34-B, um sleep), com a lista tirada do código da engine; a base da engine é a doomgeneric; a linha que dizia que a engine não precisa de `malloc` foi corrigida.

### Corrigido
- O selftest 47 (estado inicial) lia o EFLAGS com `__builtin_ia32_readeflags_u32()`, que alguns builds do GCC 13 (o GCC 13.3 do Ubuntu 24.04 em `-O2`, achado pela thread do Balun) compilam como um `pop` para um slot relativo ao `esp` a 4 bytes de onde o teste o lê, então o teste falhava em um kernel correto. Agora ele chama o novo helper `nos_debug_flags()` da libnos, cujo código de máquina está em `user/lib/arch/<arch>/nos_arch.h` e retorna o valor em um registrador. O i686-elf GCC 13.2 que compila os releases não era afetado.

<!-- entry-sha256: e2996da84bd16f52 -->
## [0.31.0] - 2026-12-12 - Fase 31: polimento geral

Programas podem usar ponto flutuante, começam em um estado conhecido com seus argumentos e podem fazer seek em um arquivo, o que o port do DOOM precisa. O shell ganha os comandos de arquivo que faltavam e erros mais claros, um mouse PS/2 funciona ao lado do USB, e o `exec()` não perde mais o controle de um programa que termina na hora.

### Adicionado

- Ponto flutuante para programas (Fase 31, docs/scheduler.md "Floating point"): o kernel liga a unidade x87 (e SSE onde a CPU tem) no boot e salva os registradores de cada processo a cada troca. Programas e o SDK não são mais compilados com `-mno-sse -mno-mmx -mno-80387`; `float` e `double` usam x87 por padrão, `-msse2 -mfpmath=sse` para SSE.
- `argc`, `argv` e um `envp` vazio na pilha de um programa novo, como se `_start(int argc, char **argv, char **envp)` tivesse sido chamado (docs/sdk.md "Starting a program"). `void _start(void)` continua funcionando. `run prog a b` passa as palavras depois do nome do programa.
- `SYS_SEEK` (45), `nos_seek()` na libnos: move a posição de um arquivo aberto, com o offset como `int64_t` na memória do usuário; `NOS_ESPIPE` (29) para um pipe ou a tela. `kernel/file_seek.h` tem `NOS_SEEK_SET`, `NOS_SEEK_CUR`, `NOS_SEEK_END`.
- Comandos de shell `rm`, `rmdir`, `cp` e `mv` (docs/shell.md "File commands and error messages"). O `cp` se recusa a copiar um arquivo sobre si mesmo ou sobre um arquivo em uso; o `mv` copia e depois remove a origem, e mantém a origem se essa remoção falhar.
- `[BOOT] Kernel ready in N ms` antes de o shell iniciar, contado do início do timer; o `boot_ok` anota isso junto com o tempo de relógio do host (só informação, sem limite).
- Caso `shell_files` da bateria: os novos comandos de arquivo, um `echo` longo e uma linha de 300 caracteres.
- Mouse PS/2 (`kernel/drivers/ps2_mouse.c`, docs/input.md): a segunda porta do i8042 na IRQ 12, pacotes padrão de 3 bytes, alimentando a Deflection com o id de dispositivo 2 (`INPUT_DEV_PS2_MOUSE`), então o Raster e o `SYS_INPUT_EVENT` o leem como o mouse USB. O log de boot diz `[MOUSE] PS/2 mouse... OK` ou `none`. O v86, que roda o Try It do site, só tem mouse PS/2.
- Vários comandos de shell em uma linha com `;` (docs/shell.md).
- Caso `ps2_mouse` da bateria: um boot sem USB, movimentos do mouse, um clique esquerdo e um direito e uma tecla apertada no meio, lidos pelo `inputmon`.
- `tools/compat/0.31/`: o `abicheck` deste release, rodado pelo caso `compat` em todo kernel posterior.
- Selftests 46 (ponto flutuante sobrevive a uma troca), 47 (estado inicial e argc/argv) e 48 (seek); 48 testes no total.

### Alterado

- `kernel/version.h` é `0.31.0`, fase 31. A ABI dos programas em `kernel/abi_note.h` é 0.31, para o `SYS_SEEK`.
- `tools/prev/` guarda o snapshot da v0.30.0 (kernel e ramfs compilados da árvore `v0.30.0` em um worktree limpo), então a entrada "previous release" do GRUB na 0.31.0 é a v0.30.0.
- Um programa começa com EFLAGS 0x202 e `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp` zerados, em vez das flags do kernel e de registradores sobrando (docs/compatibility.md R11).
- Mensagens de erro do shell dizem o que deu errado em uma frase simples, cada uma começando pelo nome do comando (`kill: no such process`, `shell: command not found: x`).

### Corrigido

- Reescrever um arquivo aberto deixava o descritor apontando para os clusters antigos, já liberados: o `vfs_write_all` agora atualiza o primeiro cluster e o tamanho do descritor.
- O argumento do `SYS_GETARG` era uma única variável global que o próximo `exec()` sobrescrevia, então um programa que perguntasse tarde podia receber o argumento de outro. Cada processo agora guarda a própria cópia.
- O `exec()` podia retornar 0 para um programa que tinha iniciado: um programa curto podia rodar, sair e liberar o slot antes de o kernel ler o pid, e a escrita do grupo de foco então atingia o próximo dono do slot. O programa agora é criado bloqueado e só fica pronto depois que o pid é lido; o `exec_pipe()` e o lançador da tecla Super fazem o mesmo.

<!-- entry-sha256: 73079f4311ae451b -->
## [0.30.0] - 2026-12-12 - Fase 30: segunda rodada de correções de auditoria

Um crash em um programa agora encerra só aquele programa, dois programas gravando arquivos ao mesmo tempo não podem mais corromper o disco, e o kernel declara as suposições que faz sobre a máquina para poder ser portado. Uma tecla apertada enquanto a máquina inicia não deixa mais o teclado morto.

### Adicionado
- Selftests 44, "uma falha em um programa encerra só aquele programa", e 45, "dois processos gravando arquivos ao mesmo tempo não os misturam" (45 testes).
- O `portable_build` também verifica todo arquivo C do kernel para x86-64 com os warnings da R8 como erros (`-fsyntax-only`, cabeçalhos de arch x86; ainda não existe `arch/x86_64`).
- Caso de teste `kbd_early`: para a CPU antes do reset do PIC com o stub do gdb do QEMU (um cliente pequeno em `tools/test/qemu_driver.py`, sem precisar do gdb), coloca o byte de uma tecla no controlador PS/2 e verifica que o teclado continua funcionando (docs/testing.md).
- `tools/compat/0.30/`: o `abicheck` deste release, rodado pelo caso `compat` em todo kernel posterior.
- `include/arch/page.h` (`ARCH_PAGE_SIZE`, 4096 no x86) e os helpers de barreira `cpu_wmb()`, `cpu_rmb()` e `cpu_mb()` em `include/arch/cpu.h`.

### Alterado
- `kernel/version.h` é `0.30.0`, fase 30.
- `tools/prev/` guarda o snapshot da v0.29.0 (kernel e ramfs compilados da árvore `v0.29.0` em um worktree limpo), então a entrada "previous release" do GRUB na 0.30.0 é a v0.29.0.
- **Um crash em um programa não para mais a máquina** (Fase 30): um erro de divisão, endereço ruim, falha de proteção ou qualquer outra exceção levantada no ring 3 encerra só aquele programa. Os arquivos dele são fechados, os filhos colhidos, quem o espera é acordado, e o log serial e a tela recebem `[FAULT] stopped NAME (pid N): <exception> at 0x..., address 0x...`. O shell de boot é a exceção: nada o reiniciaria, então uma falha ali ainda leva o fluxo de crash para o Safe Mode, que é o que o comando `crash` do shell testa. Um NMI, um double fault ou um machine check ainda para a máquina onde quer que aconteça.
- **O FAT16 faz uma operação por vez** (Fase 30): toda chamada pública do FAT16 pega um único lock pela operação inteira, não só por setor, então dois programas gravando arquivos ao mesmo tempo não podem mais escolher o mesmo cluster livre ou slot de diretório. O lock dorme em vez de girar, é recursivo e é liberado se o dono morrer segurando-o; antes de o escalonador rodar (boot, Safe Mode) ele não é pego.
- **Suposições sobre a máquina no kernel** (docs/compatibility.md R8): o tamanho de página vem de `PAGE_SIZE` em todo lugar em vez de `0x1000`/`0xFFF`; os drivers AHCI, xHCI e e1000 colocam uma barreira de escrita antes de avisar o dispositivo e uma barreira de leitura depois de ler o que ele escreveu; os handlers de syscall guardam endereços de usuário como `uaddr_t` (do tamanho de ponteiro) e endereços MMIO como `uintptr_t`; `arch_enter_user()` recebe `uintptr_t`. Os lugares em que um driver depende do mapa 1:1 de memória baixa do i686 dizem isso em um comentário.
- O ramfs lê a contagem de entradas byte a byte, e não mantém ramfs nenhum se a imagem não estiver alinhada em 4 bytes ou se a tabela passar do fim. `ramfs_count()` e `ramfs_entry()` substituem a leitura da tabela por `ramfs_base` de fora do `ramfs.c`.

### Corrigido
- **Uma tecla apertada enquanto o kernel inicia não mata mais o teclado** (achado na página "Try BooleOS" do site): o Enter para sair do menu do GRUB, solto enquanto o kernel configurava as interrupções, deixava o byte no controlador PS/2 e o reset do PIC perdia a IRQ1 dele, então o teclado ficava mudo até reiniciar no v86 e em PCs reais. O `keyboard_init()` agora descarta esses bytes (a tela de boot diz quantos, em uma linha `[KB]`) e o handler da IRQ1 ignora uma interrupção sem nada para ler.
- O `kmalloc()` arredondava tamanhos com `& ~3U`, que tem só 32 bits: em um build de 64 bits teria cortado todo tamanho. Os tamanhos agora são arredondados para o tamanho de ponteiro (4 bytes no i686, então nada muda aqui).
- O `release_checklist` comparava a primeira linha de um `ABICHECK.out` guardado com o número do release; agora compara com a ABI de programas de `kernel/abi_note.h`, que a 0.30 deixa em 0.29 (nenhuma chamada de sistema mudou).
- A corrida do FAT16 documentada desde a 0.22 (dois processos gravando o mesmo setor de diretório) é fechada pelo lock acima.

<!-- entry-sha256: 2c787f3f8c77b35f -->
## [0.29.0] - 2026-12-12 - Fase 29: compatibilidade de syscalls

Os programas ganham códigos de erro com nome, um relógio que não dá a volta e chamadas que recusam o que não conhecem. Todo release a partir de agora guarda um programa de teste que os kernels posteriores têm que continuar rodando sem mudança, e um app pode trazer um build por arquitetura em uma pasta só.

### Adicionado
- Códigos de erro (Fase 29, docs/compatibility.md R6): `kernel/nos_errno.h` dá nome a eles com os números do Linux (`NOS_ENOENT` 2, `NOS_EBADF` 9, `NOS_EINVAL` 22, ...), e uma chamada de sistema que falha agora retorna o código negativo que diz o porquê em vez de um simples -1. O `docs/syscalls.md` tem uma seção "Errors" com o que cada código significa aqui. Um programa que testa `< 0` continua funcionando; um que testa `== -1` não enxerga mais a maioria das falhas.
- `SYS_CLOCK` (43): o tempo desde o boot em nanossegundos, como um `uint64_t` que o programa passa (R4). O id do relógio de tempo real é reservado e retorna `-ENODEV` até existir um driver de RTC. O kernel mantém uma contagem de ticks de 64 bits, então o relógio não dá a volta depois de 497 dias como o `SYS_UPTIME`.
- `SYS_ICMP_ECHO` (44): o `SYS_PING` com o timeout em milissegundos, o ida e volta em nanossegundos, um campo de tamanho em `nos_echo_t` (R5) e códigos de erro. O `ping` do shell usa ele; a saída é a mesma.
- libnos: `nos_clock()` e `nos_icmp_echo()`. `nos_setcolor()` e `nos_set_raw_mode()` agora retornam o resultado do kernel.
- Selftest 43, "códigos de erro e o relógio em nanossegundos" (43 testes). O caso `ahci_disk` lê o total esperado do caso `selftest` em vez de um número fixo.
- O `docs/syscalls.md` tem colunas *since* e *status* (R12), e o `release_checklist` as confere: toda chamada tem as duas, *since* não é mais novo que o release, e nada é `stable` antes da 1.0.
- **Teste de compatibilidade binária** (caso `compat` do `make test`, a checagem por trás da promessa da 1.0): `tools/compat/X.Y/` guarda programas compilados de releases anteriores com as linhas que cada um tem que imprimir (`*.out`, uma expressão regular por linha), e o caso roda todos eles no kernel atual. Começa com o `hello` do SDK da 0.27 (compilado antes de os programas carregarem a nota de ABI) e da 0.28. Todo release a partir da 0.29 adiciona `ABICHECK.ELF`, compilado pelo novo `user/abicheck.c`: ele chama as chamadas de processo, arquivo, pipe e relógio e imprime os códigos de erro que recebe de volta, então uma mudança em qualquer uma delas em um kernel posterior quebra o build. O `release_checklist` confere que os arquivos `ABICHECK` do próprio release estão lá. O formato está em `tools/compat/README.md`.
- O `docs/syscalls.md` foi dividido: a lista de chamadas, com argumentos e resultados, é a mesma em toda arquitetura, e a seção "x86 32-bit binding" diz como um programa entra no kernel ali (`int 0x80`, registradores). Também diz quais chamadas imprimem texto para pessoas (`SYS_PS`, `SYS_READDIR`, `SYS_PCI_LIST`, `SYS_USB_LIST`) e não são um formato para interpretar (R11).

### Alterado
- `kernel/version.h` é `0.29.0`, fase 29.
- A ABI dos programas é 0.29 (`kernel/abi_note.h`), já que os valores de erro e duas chamadas novas a mudaram. Um programa 0.28 ainda carrega (política pré-1.0, R10).
- `SYS_UPTIME` e `SYS_PING` estão obsoletos: continuam funcionando sem mudança até a 1.0 removê-los. `fetch` e `sdk/hello.c` leem o tempo com `nos_clock()`.
- `SYS_SET_RAW_MODE` aceita só 0 e 1, e `SYS_SETCOLOR` só as cores de 0 a 15; qualquer outra coisa é `-EINVAL` (R5).
- **Apps com mais de uma arquitetura** (`docs/compatibility.md`): um app pode ser uma pasta `NAME.APP` com um ELF por arquitetura (hoje `I686.ELF`) e um `MANIFEST` `key=value` (name, version, arches, abi). `run name.app` carrega o arquivo para esta máquina; um app sem build para ela falha com `-ENOEXEC` e avisa. O kernel não lê nada do manifesto: a nota de ABI do ELF decide, como em todo programa. `tools/mkapp.py` cria a pasta; caso `app_dir` do `make test`. A bateria de testes agora pode colocar arquivos em pastas no disco de teste.
- `CLAUDE.md`: dois itens na Definition of Done: um release a partir da 0.29 guarda os arquivos `ABICHECK`, e uma chamada de sistema nova ganha *since*/*status* em `docs/syscalls.md` e códigos de erro com nome.
- Programas de usuário e os exemplos do SDK linkam a libgcc (`-lgcc`), os helpers de inteiros do compilador para divisão de 64 bits em uma CPU de 32 bits. Um programa que dividia um `uint64_t` não linkava antes.
- `tools/prev/` guarda o snapshot da v0.28.0 (kernel e ramfs compilados da tag `v0.28.0` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.28.0.
- O CI tem um segundo job, `newest-gcc`: `source_rules` e `portable_build` com o release mais novo do GCC (`gcc:latest`), então um warning que só um compilador mais novo dá também falha no CI (docs/testing.md, "CI").

### Corrigido
- O `edit` montava uma linha de 32 espaços em um `char[32]` sem espaço para o 0 da string. O GCC 15 em diante avisa sobre isso (`-Wunterminated-string-initialization`), então o `portable_build` falhava em uma máquina com GCC 16 enquanto o compilador mais antigo do CI passava. O vetor agora tem espaço para o 0, e o `source_rules` falha em qualquer vetor `char` que uma string preenche exatamente.

<!-- entry-sha256: b93c6851ffe7fe13 -->
## [0.28.0] - 2026-12-12 - Fase 28: framebuffer e a interface gráfica Raster

O BooleOS agora inicia em um lançador gráfico por padrão. O console desenha no framebuffer com a fonte própria do BooleOS, o Raster mostra os programas como blocos que você abre com o teclado ou o mouse, e a tecla Windows abre o Raster de qualquer lugar. Os programas agora carregam a versão de ABI para a qual foram compilados, e o código segue regras que o mantêm portável para as arquiteturas planejadas depois da 1.0.

### Alterado
- `kernel/version.h` é `0.28.0`, fase 28.
- `tools/prev/` guarda o snapshot da v0.27.0 (kernel e ramfs compilados da tag `v0.27.0` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.27.0.
- **Chamadas de sistema recusam o que não conhecem** (`docs/compatibility.md` R5): `SYS_INPUT_EVENT` retorna -1 em um bit de flag desconhecido, `SYS_FB_TAKE` aceita só 0 ou 1, e `SYS_FB_BLIT` confere o novo campo `reserved` de `fb_rect_t` (agora 24 bytes). Um número de syscall desconhecido é registrado só na porta serial; antes também imprimia uma linha na tela, então qualquer programa podia escrever ali por meio dele.
- O kernel, os programas e o SDK compilam com `-mno-sse -mno-mmx -mno-80387`: o kernel ainda não salva os registradores da FPU entre processos (Fase 31), então ponto flutuante é erro de build em vez de corrupção silenciosa.
- O `portable_build` também compila com `-funsigned-char`, `-Wcast-align=strict` e os warnings de cast de tamanho de ponteiro como erros.
- Os casos de teste escolhem as entradas do GRUB pelo título (`grub_boot()` em `tools/test/qemu_driver.py`), nunca pela posição, já que o menu difere entre builds nightly, estáveis e de snapshot.
- `sdk/Makefile` e `user/Makefile` recebem `ARCH` (`x86`) e adicionam `user/lib/arch/$(ARCH)` ao caminho de includes.
- O CI em `nightly` e `current` roda os casos de teste em três jobs paralelos (`make test SHARD=k/3`, grupos equilibrados pelo `COST` de cada caso), uns 3,5 minutos em vez de 7; todo caso continua rodando uma vez. O gate de release na `stable` não mudou.
- O `run` diz "could not start the program (reason above)" em vez de "program not found" quando o `exec()` falha, já que a linha do kernel acima já dá o motivo.
- Linhas de boot e de `exec` imprimiam endereços como `0x0x...` (a mensagem e o `console_put_hex()` colocavam `0x` os dois); agora `0x...` uma vez só.

### Adicionado
- `docs/compatibility.md`: o plano de compatibilidade de longo prazo. O que a ABI promete a partir da 1.0 (a interface de syscalls do kernel, já que a libnos é linkada estaticamente), treze regras que valem agora com a checagem que impõe cada uma (estruturas de layout fixo, tempo e offsets de 64 bits, flags desconhecidas rejeitadas, chamadas só pela libnos, um build de CI em uma segunda arquitetura), o trabalho que cada fase até a 1.0 faz, o plano de port pós-1.0, o que outros sistemas enfrentaram e o que não será suportado. Linkado no `README.md` e na Fase 29 do `ROADMAP.md`.
- **Cathode, um console em framebuffer (Fase 28-A).** O GRUB agora configura um framebuffer linear 1024x768x32 (uma tag Multiboot2 opcional, então uma máquina sem ele inicia em modo texto como antes) e o `kernel/drivers/cathode.c` desenha nele: pixels, retângulos e glifos da fonte 5x8 própria do BooleOS (`tools/font/booleos-5x8.txt`, transformada em `kernel/drivers/font_data.c` pelo `tools/gen_font.py`). O console 80x25 é desenhado nele em escala 2 com a paleta VGA, centralizado, então tudo que imprimia antes continua com a mesma cara. O framebuffer é mapeado na janela MMIO do kernel depois da paginação. Nova entrada do GRUB `BooleOS (text mode)`; o Safe Mode e a entrada de release anterior ficam em modo texto. Detalhes em `docs/graphics.md`.
- **Raster, o lançador gráfico (Fase 28-B).** `raster` no shell: uma grade de blocos escolhidos com as setas e Enter ou com o mouse USB. Um bloco roda o programa no console e volta depois de uma tecla. Os blocos vêm de `raster.apps` no ramfs e de `/apps.txt` no disco (`program|label|description`, até 64), então um programa novo aparece ao adicionar uma linha; a grade cabe na tela e vai para páginas com PgUp/PgDn, Home/End e os botões `<` `>` quando há mais blocos do que cabem.
- `SYS_FB_INFO` (40), `SYS_FB_TAKE` (41) e `SYS_FB_BLIT` (42): um programa lê o tamanho da tela, pega a tela do console e copia pixels para ela. Um processo que sai devolve a tela. Wrappers na libnos `nos_fb_info()`, `nos_fb_take()`, `nos_fb_blit()`.
- O tratador de crash pega a tela de volta antes de imprimir, então o texto do crash aparece por cima da imagem de um programa. `crash fb` no shell testa isso.
- **Regras de portabilidade para programas (Fase 28-C, `docs/compatibility.md`).** Programas chegam ao kernel só pela libnos; a instrução que entra no kernel e o resto do código de máquina que a libnos precisa ficam em `user/lib/arch/x86/nos_arch.h`. `nos_syscall()` e `nos_debug_fault()` substituem o assembly inline que o `selftest` e o comando `crash` do shell tinham. As estruturas da ABI (`input_event_t`, `fb_info_t`, `fb_rect_t`) têm tamanhos e offsets conferidos em tempo de compilação (`kernel/abi.h`). O `CLAUDE.md` tem as regras.
- Casos de teste `framebuffer` (toda célula do console comparada com os pixels da tela, `crash fb`, a entrada de modo texto), `raster` (teclas e o mouse USB no Raster, conferidos nos pixels, mais 27 blocos em três páginas a partir de um `/apps.txt`) e `portable_build` (libnos, todo programa e os exemplos do SDK compilados para x86-64 com `-Werror`, sem QEMU). O `source_rules` também falha com assembly em `user/` ou `sdk/` fora de `user/lib/arch/`, e com um `font_data.c` que não bate com o arquivo de fonte.
- O driver de teste lê a tela do framebuffer além do modo texto.
- Selftest 42: bits de flag desconhecidos e um campo reservado diferente de zero são recusados (42 testes no total).
- **Nota de ABI do BooleOS em todo programa** (docs/compatibility.md R10): a libnos adiciona uma nota ELF de 28 bytes (`PT_NOTE`, dono `BooleOS`) com a versão de ABI para a qual o programa foi compilado (`kernel/abi_note.h`, 0.28). O `exec()` a lê antes de carregar: um programa compilado para uma ABI mais nova é recusado com "this program needs BooleOS X.Y or later"; um sem nota ou com nota mais antiga ainda roda, com um aviso só no log serial. A partir da 1.0 a nota é obrigatória e programas compilados antes da 1.0 são recusados com "recompile it".
- Caso de teste `abi_note` (uma cópia marcada 255.0 é recusada, uma cópia sem nota roda); o `elf_load` confere que todo programa compilado carrega a nota atual e roda a política em notas montadas à mão.
- **A tecla Super (Windows)** abre o Raster de qualquer lugar: no prompt do shell, por cima de um programa iniciado no shell, ou por cima de um programa iniciado no Raster. O programa de baixo espera e mantém o seu lugar (o shell guarda uma linha digitada pela metade), e não recebe nenhuma das teclas digitadas no Raster. Super dentro do Raster o fecha. Novo `kernel/launcher.c`, docs/input.md "Super key", caso de teste `super_key`.
- Texto que um programa escreve no console enquanto é dono do framebuffer vai só para o log serial, então não aparece mais no console quando o console volta.
- ROADMAP: janelas e Alt+Tab vão para "After 1.0: windows".
- **Menu de boot:** a entrada padrão inicia com `gui` e o shell abre o Raster antes do primeiro prompt (Esc, Super ou o bloco de saída dão o prompt). "BooleOS (GUI debug)" (só em builds nightly) substitui o "serial debug mode": detalhe serial de `debug`, o shell, sem Raster. "BooleOS (text mode)" é o shell em texto VGA.
- Submenu Reboot do Safe Mode: "3. GUI debug (reset boot failure counter)" grava uma chave de uso único `next_boot=guidebug`; o próximo boot é um boot GUI debug (`[BOOT] GUI debug (asked for in Safe Mode)`), e o seguinte é normal. docs/safemode.md "Boot menu", caso de teste `boot_menu`.

### Corrigido
- O contador de falhas de boot só voltava a 0 na primeira leitura do teclado no fd 0. Com a entrada padrão abrindo o Raster, que lê eventos de entrada, um boot que ficasse no Raster contava como boot com falha, e três deles mandariam o próximo boot para o Safe Mode. O primeiro evento de entrada lido agora também conta (o `boot_menu` confere o contador com o Raster aberto).
- O driver de teste podia ler o menu do GRUB enquanto o GRUB ainda o desenhava (uma entrada cortada em "(previous rel"); agora espera a linha da contagem regressiva, que é desenhada por último.
- As entradas de boot `BooleOS (text mode)` e Safe Mode subiam no framebuffer: o carregador multiboot2 do GRUB definia o modo gráfico a partir do pedido de framebuffer do kernel depois de `gfxpayload=text`. O `gfxpayload=text` agora vem depois das linhas `multiboot2` e `module2`.

<!-- entry-sha256: 0ed9500109020fb2 -->
## [0.27.0] - 2026-12-12 - Fase 27: memória do kernel e arch/x86

O kernel agora pode usar memória acima de 8 MB e rodar programas de até 16 MB, e o código específico do x86 fica em uma pasta própria, pronto para outras arquiteturas depois da 1.0.

### Adicionado
- **Memória do kernel acima de 8 MB (Fase 27-A).** O kernel agora tem um mapa direto da RAM física em `0xC0000000` (páginas de 4 MB, até 512 MB), um heap de 64 MB em `0xE0000000` e uma janela MMIO em `0xE4000000` (`vmm_map_mmio()`). O PMM gerencia até 512 MB e entrega primeiro os quadros altos; `pmm_alloc_page_low()` dá quadros abaixo de 16 MB para drivers que precisam (anéis do e1000). A tabela do espaço de endereçamento está em `docs/memory.md`.
- O `exec()` aceita programas de até 16 MB (parava em 192 KB). Caso de teste `bigprog`: um programa com 1 MB de dados inicializados e 4 MB de `.bss` é copiado para o disco e rodado quatro vezes; todo byte é conferido e `Heap`/`PMM` não podem se mover depois da primeira execução. Caso de teste `heap`: depois de uma execução dessas o `Heap` livre fica acima de 1 MB, e rodadas de programas curtos mais outro grande deixam `Heap` e `PMM` sem mudança.
- `LICENSES/GPL-3.0-or-later.txt`, uma cópia do `COPYING` com o nome SPDX, então a árvore segue o layout REUSE (`reuse lint`). O caso `release_checklist` confere que toda licença tem o arquivo em `LICENSES/` e que a cópia bate.
- `docs/arch.md`: o que é específico do x86 e as interfaces que um port implementa.
- Testes 35 a 41 do selftest (Fase 27), 41 no total: um programa de 12 MB (`bigmem`, novo no ramfs) roda acima da marca de 8 MB e devolve as páginas; 200 rodadas de `fork()`+`exec()`+exit não vazam nenhuma página, byte de heap ou slot de processo; números de syscall inválidos retornam -1; syscalls recusam endereços do kernel e buffers que cruzam para o espaço do kernel; `exec()` de um programa inexistente falha limpo; uma espera de 50 ticks do timer, também cronometrada pelo relógio do host na bateria; e um teste de disco cheio que enche o disco duas vezes e confere que as escritas falham limpo, os arquivos ficam intactos e o espaço volta. O teste de disco cheio só roda em um disco com o arquivo marcador `FULLTEST.OK`, que a bateria coloca no disco de teste dela.
- Caso de teste `input_queue`: `make test-input` compila o `kernel/input.c` real no host com `tools/test_input_queue.c` (ordem dos eventos, ids de dispositivo, modificadores, o texto que uma tecla dá, fila cheia, volta ao início). Não existe jeito de injetar um evento de entrada a partir do espaço de usuário, e isso evita uma syscall só de teste.
- Caso de teste `mem_sizes`: inicia com 32 MB e com 1 GB de RAM; o PMM gerencia o que há até o limite de 512 MB e o `bigprog` roda nos dois.
- `Vm(disk_files=...)` no driver de teste copia arquivos do host para o disco FAT16 da VM antes do boot, e `Vm(mem=...)` define o tamanho da RAM.

### Alterado
- **`user/lib/` (libnos: os wrappers de chamadas de sistema, a família printf, a tabela de mensagens) é MIT a partir desta versão**, como o `sdk/`; era LGPL-3.0-or-later na 0.25.0 e na 0.26.0, e esses releases mantêm essa licença. Programas linkam essas bibliotecas estaticamente, e sob a LGPL um programa fechado teria que distribuir os arquivos objeto para a biblioteca poder ser relinkada; sob MIT distribui só o aviso. Kernel, ferramentas e programas de usuário continuam GPL-3.0-or-later com a exceção de chamadas de sistema. O `COPYING.LESSER` saiu, já que nenhum arquivo é mais LGPL; `LICENSE`, o texto da exceção de syscall, `README.md`, `CONTRIBUTING.md`, `CLAUDE.md`, `PROGRESS.md`, `docs/quickstart.md`, o modelo do `README.txt` do release e o `release_checklist` acompanham.
- `kernel/version.h` é `0.27.0`, fase 27.
- `tools/prev/` guarda o snapshot da v0.26.0 (kernel e ramfs compilados da tag `v0.26.0` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.26.0.
- O `tools/verify_release.sh` lê o Release e baixa o zip pela API REST do GitHub (`gh api`) em vez de `gh release view`/`gh release download`, então também roda onde a API GraphQL não está disponível.
- `CLAUDE.md`: depois que o Release é publicado, o checklist de release roda o workflow `update.yml` do site para o site mostrar a nova versão.
- Tabelas de páginas, quadros de usuário, os anéis do AHCI e do xHCI e o carregador ELF acessam a memória física por `phys_to_virt()` em vez de depender de quadros mapeados por identidade. O mapa de identidade agora cobre só os primeiros 8 MB, que o código de boot e os drivers legados usam.
- **O código x86 foi movido para `arch/x86/` (Fase 27-B).** O código de boot, GDT/IDT/PIC/TSS/PIT, a troca de contexto, a entrada em modo usuário, a leitura do Multiboot2 e o código de paginação agora ficam em `arch/x86/`. O resto do kernel usa pequenas interfaces neutras em `include/arch/` (`cpu.h`, `io.h`, `interrupts.h`, `timer.h`, `context.h`) em vez de `cli`/`sti`/`hlt` inline, helpers de E/S de porta copiados e um frame de pilha x86 montado à mão em `process.c`. Sem mudança de comportamento. O caso de teste `source_rules` agora falha com assembly ou um cabeçalho `arch/` usado fora de `arch/`.
- O `make test-elf` verifica programas grandes (por tamanho de arquivo ou de memória) com passos de truncamento mais grossos e menos rodadas de fuzz, então continua rodando em segundos.

### Corrigido
- Reescrever um arquivo em um disco FAT16 cheio (`SYS_WRITE_FILE`) o corrompia e perdia espaço: `fat16_write_file()` liberava os clusters antigos, escrevia por cima e então falhava quando o conteúdo novo não cabia. Agora confere o espaço primeiro, escreve em clusters novos quando pode e libera a cadeia antiga só depois, e retorna -1 sem mudar nada quando o conteúdo não cabe. Achado pelo novo selftest de disco cheio.
- O driver de teste lia a tabela de processos com o tamanho de registro errado, então todo slot depois do primeiro era lixo nos dumps de estado.
- A pilha de usuário de um programa novo não era limpa, então ele podia começar com bytes que um processo anterior deixou nos mesmos quadros. O `exec()` agora zera os quadros da pilha, como o carregador ELF já fazia com código e dados.
- A linha de boas-vindas do shell mostrava três caracteres errados no lugar de um travessão: a mensagem tinha um travessão UTF-8, que o modo texto VGA (code page 437) desenha como três outros caracteres. Essa linha, o texto do `help` e a linha de boot "no module" do kernel agora usam ASCII puro, e o novo caso de host `source_rules` falha se um literal de string em `kernel/`, `user/` ou `sdk/` tiver caractere não ASCII.

<!-- entry-sha256: d341cb8bd71ae3a6 -->
## [0.26.0] - 2026-12-12 - Fase 26: USB HID via xHCI

O BooleOS agora controla um teclado e um mouse USB por um controlador xHCI, e todo dispositivo de entrada alimenta uma única fila de eventos que os programas podem ler.

### Adicionado
- **Teclado e mouse USB por xHCI (Fase 26-A a 26-E).** `kernel/drivers/xhci.c`: acha o controlador pela classe PCI, o toma do BIOS, o reseta, configura o anel de comandos, o anel de eventos e o array de contextos de dispositivo (memória estática abaixo de 8 MB), reseta as portas do hub raiz com dispositivo e enumera cada um (Enable Slot, Address Device, descritores, SET_CONFIGURATION e, para um teclado ou mouse HID boot, SET_PROTOCOL, SET_IDLE e Configure Endpoint para o endpoint de interrupção). Depois da enumeração do boot, o anel de eventos é esvaziado a partir da interrupção do timer. O `kernel/drivers/usb_hid.c` transforma relatórios de boot em eventos de entrada, com repetição de tecla do lado do host (500 ms, depois a cada 40 ms). Ainda sem hotplug, hubs ou interrupções; o Safe Mode continua só PS/2. Detalhes em `docs/usb.md`.
- **Deflection, uma fila de entrada para todo dispositivo (Fase 26-F).** `kernel/input.c` com `input_event_t` e os códigos de tecla do BooleOS em `kernel/input_event.h`. O driver PS/2 e o driver USB HID empurram eventos de tecla, movimento e botão; `SYS_READ`, `SYS_READ_RAW` (o editor), a tela de crash e o Safe Mode leem dela, então um teclado USB funciona em todo lugar em que o PS/2 funcionava. Detalhes em `docs/input.md`.
- `SYS_USB_LIST` (38) com o comando de shell `lsusb`, e `SYS_INPUT_EVENT` (39) com o programa `inputmon`, que imprime eventos até Esc. Wrappers na libnos `nos_usb_list()` e `nos_input_event()`.
- Caso de teste `usb_hid`: inicia com `qemu-xhci`, `usb-kbd` e `usb-mouse`; confere a enumeração, `lsusb`, um comando de shell digitado no teclado USB, ids de dispositivo no `inputmon`, repetição de tecla, movimento do mouse e um clique, e que as teclas lidas pelo `inputmon` não chegam ao shell. `Vm(usb=True)`, `press(..., device=USB)` e `mouse_move()`/`mouse_button()` no driver de teste.
- `pci_find_class()` em `kernel/drivers/pci.c`.

### Alterado
- O `kernel/keyboard.c` não mantém mais um buffer de caracteres: traduz scan codes em códigos de tecla e os empurra para a fila de entrada.
- `kernel/version.h` é `0.26.0`, fase 26.
- `tools/prev/` guarda o snapshot da v0.25.0 (kernel e ramfs compilados da tag `v0.25.0` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.25.0.
- O caso `stability` do gate de release inicia cada VM até o prompt do shell, não só até a linha do FAT16, e boot sim, boot não tem o controlador, o teclado e o mouse USB.

### Corrigido
- **Triple fault logo depois de "Shell started!", cerca de 1 boot em 200 sob carga.** `scheduler_run_once()` marca um processo como atual e rodando algumas instruções antes de `context_switch()` salvar o ponteiro de pilha do escalonador. Um tick do timer nesse intervalo que encontrasse a fatia de tempo esgotada voltava para o escalonador por um ponteiro de pilha que ainda não tinha sido salvo (0 na primeira troca). A fatia pode parecer esgotada ali porque o QEMU entrega ticks atrasados em rajada quando o host está ocupado. O timer agora só preempta um processo quando o tick interrompeu aquele processo, o que quer dizer que o handler roda na pilha de kernel do próprio processo. Achado pelo gate de release (o `usb_hid` travou uma vez); um build que mantém o intervalo aberto por 12 ticks travava em todo boot antes da correção e inicia depois dela. Detalhes em `docs/scheduler.md`.

<!-- entry-sha256: 5467e74dc718f5ad -->
## [0.25.0] - 2026-12-12 - Fase 25: driver de disco AHCI

O BooleOS agora pode usar um disco SATA atrás de um controlador AHCI. O release também adiciona as checagens que um release `stable` tem que passar, uma nova licença para o código a partir desta versão e um roadmap mais longo.

### Adicionado
- **Driver de disco AHCI (SATA) (Fase 25).** `kernel/drivers/ahci.c`: acha o controlador pela classe PCI, inicia a primeira porta SATA, lê o IDENTIFY (LBA48 e tamanho) e faz `READ DMA EXT`/`WRITE DMA EXT` um setor por vez, por polling, com as interrupções desligadas pelo tempo de um comando, só com buffers estáticos (então funciona no Safe Mode e antes do PMM/heap/escalonador), e toda espera limitada, com reset da porta em caso de falha. O HAL escolhe o backend: `block_init()` usa o disco IDE se houver um e o disco AHCI caso contrário; `block_vmm_ready()` mapeia os registradores do controlador depois do `vmm_init()` (no `kmain` e no init do próprio Safe Mode). O mesmo kernel agora inicia na máquina `-machine q35` do QEMU. Detalhes em `docs/ahci.md`. Novo caso `ahci_disk` (boot só com AHCI, o selftest 34/34 e um teste de persistência nele, IDE preferido quando há os dois, `-machine q35`), e o `safemode` agora percorre o Safe Mode também em uma máquina só com AHCI.
- **Gate de release para a `stable`: `make test-stable`.** Ele monta o zip do release com o novo `tools/make_release.sh` (ISO, disco vazio, `README.txt` a partir de `tools/release_readme.txt`) e roda todo caso do `make test` contra a própria ISO e o próprio disco do zip (`BOOLEOS_TEST_ISO`, `TEST_DISK`), então o Safe Mode, a entrada de release anterior do GRUB, o selftest e os casos de rede testam o artefato que é publicado. Quatro casos novos, marcados com `STAGE = "stable"` e pulados pelo `make test` simples: `zip_artifact` (conteúdo do zip, disco vazio, entradas BIOS e UEFI, comando do README), `zip_uefi` (a ISO inicia sob OVMF), `stability` (300 boots, qualquer um sem o disco reprova) e `release_checklist` (versão, CHANGELOG, banner, `SECURITY.md`, `PROGRESS.md`, tabela de syscalls, `tools/prev`, links da documentação, texto em inglês, cabeçalhos SPDX, árvore limpa; também roda no contêiner do CI, que não tem checkout git).
- `tools/verify_release.sh vX.Y.Z`: confere uma tag e um Release publicados (tag anotada na `stable`, não é rascunho, formato de título e corpo, conteúdo do zip).
- **Nova licença a partir dos builds de desenvolvimento da 0.25.0.** Kernel, ferramentas e programas de usuário: GPL-3.0-or-later com uma exceção de chamadas de sistema (um programa que só usa as syscalls não é coberto pela GPL, como a nota de syscall do Linux). `user/lib/` (as bibliotecas que os programas linkam): LGPL-3.0-or-later. `sdk/` (o modelo de programa novo): MIT. Versões até a 0.24.2, inclusive, foram publicadas sob MIT e continuam MIT. Arquivos novos: `COPYING` (GPLv3), `COPYING.LESSER` (LGPLv3), `LICENSES/MIT.txt`, `LICENSES/LicenseRef-BooleOS-syscall-exception.txt`; o `LICENSE` agora é a visão geral. Todo arquivo fonte ganhou uma linha `SPDX-License-Identifier:` (119 arquivos); `README.md`, `CONTRIBUTING.md`, `docs/quickstart.md`, o modelo do `README.txt` do release e o `CLAUDE.md` (nova seção "License") acompanham, e o `release_checklist` reprova um arquivo fonte sem a linha.
- `Vm(ahci=True)` no driver de teste coloca o disco atrás de um controlador AHCI ICH9 (`ahci="both"`: IDE mais um segundo disco AHCI).

### Alterado
- **Três branches em vez de dois.** A `nightly` recebe tudo, testado ou não. A nova `current` recebe só commits que passaram no `make test` e tiveram o CI verde na `nightly`, com fast-forward para aquele commit exato. A `main` foi renomeada para `stable` (o branch padrão): só versões lançadas, toda tag e todo zip saem dela, e ela só recebe merges da `current`. Nada foi apagado, e as tags de release não mudaram. `CLAUDE.md` (estratégia de branches, o checklist de release, a regra de push, a nota de fallback do Safe Mode), `docs/setup.md` e `SECURITY.md` acompanham.
- O CI roda `make test` nos pushes para `nightly` e `current` e `make test-stable` na `stable` (`tools/ci_test.sh` aceita `STAGE=stable`, instala `grub-efi-amd64-bin`, `ovmf`, `zip`, `unzip`; o timeout do job é de 60 minutos). As execuções na `current` e na `stable` confirmam uma promoção.
- `CLAUDE.md`: uma seção "Promotion gates" (o que a `current` e a `stable` precisam), o checklist de release pede o `make test-stable` e a publicação do zip que ele montou, e uma regra permanente: antes de fechar qualquer versão, ler o CLAUDE.md inteiro, fazer o checklist todo e conferir item por item contra os arquivos.
- **ROADMAP.md: nova Fase 27, redesenho do heap e do mapa de identidade + separação de arquitetura (`arch/x86`).** As antigas Fases 27 a 31 agora são 28 a 31 e 34 (GUI, compatibilidade de syscalls, correções de auditoria, polimento, DOOM); as referências em `README.md`, `PROGRESS.md`, `SECURITY.md`, `docs/` e nos comentários do código acompanham, e entradas antigas do CHANGELOG ficam como estavam. A Fase 29 (compatibilidade de syscalls) ganha um item para tornar a ABI de syscalls independente da arquitetura antes de ser congelada, e uma seção curta "After 1.0" apresenta os ports (x86-64, ARM, LoongArch, RISC-V), o teste de boot x86-64 mínimo perto do fim da 0.x e a LTS de 32 bits congelada. A Fase 25 no roadmap não diz mais que `-machine q35` é obrigatório (veja `docs/ahci.md`). Também no roadmap: a Fase 29 ganha um teste de compatibilidade binária (os programas compilados de cada release rodam a cada mudança no CI); nova Fase 32 (FAT32, com FAT16 continuando a funcionar, mais um instalador que coloca o sistema em um disco e inicia dele) e nova Fase 33 (a bateria de testes no Bochs e no VirtualBox, sem tela, além do QEMU), as duas antes do port do DOOM, que agora é a Fase 34.
- `tools/prev/` guarda o snapshot da v0.24.2 (kernel e ramfs compilados da tag `v0.24.2` em um worktree limpo), então a entrada "previous release" do GRUB nesta versão é a v0.24.2.
- `kernel/version.h` é `0.25.0`, fase 25.

### Corrigido
- `boot/linker.ld` ainda tinha comentários em português depois da 0.24.1 (achado pelo `release_checklist` rodado na árvore `v0.24.2`); foram traduzidos, e o cabeçalho agora diz `i686-elf` em vez de `x86_64-elf`.

<!-- entry-sha256: b593d52c9ad548fe -->
## [0.24.2] - 2026-12-12 - Patch: bugs conhecidos da 0.24.0 corrigidos

Os bugs deixados em aberto no `docs/TODO.md` pela 0.24.0, cada um reproduzido ou rastreado primeiro, corrigido na causa e coberto por um caso do `make test` onde um teste consegue chegar.

### Corrigido
- **O `probe()` do ATA dizia "no disk" em cerca de 1 boot em 100** (`kernel/drivers/ata.c`). O rastro do boot que falhou mostrou a causa: depois do soft reset o BSY baixa na hora, mas o master ainda lê status `0x00` (boots bons leem `0x50`), e o IDENTIFY enviado nesse momento é ignorado, então os quatro slots voltavam vazios. Agora o `probe()` segura o SRST por um atraso de verdade, espera 2 ms (um tick) depois dele e faz polling do status esperando DRDY (até 300 ms) antes do IDENTIFY; o `ata_init()` varre de novo, até 3 passadas, se ninguém respondeu. Medido: 1 falha em 120 boots antes, 0 em 300 boots depois (4 VMs em paralelo). O rastro `TEMP-DEBUG(ata-probe)` foi removido, o caso `boot_flake` não carrega mais XFAIL, e o `booted_vm()` e o caso `safemode` não repetem mais um boot sem disco. Detalhes em `docs/filesystem.md`, "Disk detection".
- **Um processo morto dentro de um comando ATA deixava o disco morto ou acordava o processo errado** (`kernel/drivers/ata.c`, `kernel/process.c`). O `process_exit()` agora chama `ata_process_exited()`: tira o processo da contabilidade de espera de IRQ e de espera do gate e, se o processo era dono do gate, reseta o canal e libera o gate. Antes, o gate ficava preso e todo acesso posterior ao disco bloqueava para sempre, e um slot reusado podia ser acordado por uma IRQ que não era para ele. O novo caso `ata_kill` mata o `selftest` 12 vezes, cada uma dentro de uma operação de disco, e exige que o `ls` funcione depois de cada kill: falha no kernel antigo (o `ls` depois do kill nunca volta) e passa agora.
- **O heap do kernel perdia 44 bytes quando o `selftest` era morto durante "file create"** (`kernel/syscall.c`, `kernel/exec.c`, `kernel/process.c`). Os 44 bytes eram a cópia dos dados do usuário feita pelo `sys_write_file()` (27 bytes mais o cabeçalho do alocador), segurada enquanto o processo bloqueia no disco; um processo morto nunca a libera. O `sys_write_file()` e o `exec()` agora registram o buffer com `process_track_kbuf()` e o `process_exit()` libera o que ainda estiver registrado. O `pmm_leak` agora exige que Heap e PMM sejam os mesmos depois do kill (falhava com `Heap -44 B` no kernel antigo). O `exec()` também vazava a cópia do programa quando o `vmm_create_directory()` falhava; corrigido.
- **Um filho reservado pelo `SYS_EXEC_PIPE` ficava bloqueado para sempre se o pai morresse primeiro** (`kernel/syscall.c`, `kernel/process.c`). `process_t.reserved_by` registra o pai enquanto o filho está reservado; `reap_reserved_children()` colhe esses filhos quando o pai sai ou é morto. A janela tem poucas instruções, então nenhum caso da bateria chega lá; este foi corrigido lendo o código, não provado por um teste (`docs/scheduler.md`).
- **O `elf_load()` vazava um quadro quando dois segmentos `PT_LOAD` dividiam uma página** (`kernel/elf.c`): alocava um quadro novo para cada página de cada segmento e o mapeava por cima do primeiro. Uma página já mapeada agora é reaproveitada. O teste de host (`tools/test_elf_load.c`) tem uma imagem montada à mão com dois segmentos em uma página e conta os quadros vivos; falha no carregador antigo e passa agora. Nenhum programa da árvore tinha segmentos assim.

### Adicionado
- Casos `ata_kill` e `elf_load` na bateria (12 casos ao todo). O `elf_load` roda o `make test-elf` no diretório de build da própria bateria.

### Alterado
- `kernel/version.h` é `0.24.2`; a fase continua 24. O banner do README e o `SECURITY.md` acompanham.
- `tools/prev/` ainda guarda o snapshot da v0.24.1, então a entrada "previous release" do GRUB nesta versão é a v0.24.1.
- O `docs/TODO.md` mantém só os travamentos do selftest, que não se reproduzem (0 em 280 execuções desde a correção do loop ocioso, e nenhum nas execuções do `make test` depois dela), com o motivo de não ter sido corrigido.
- `PROGRESS.md`: a dívida do probe ATA sumiu, e duas notas de arquitetura foram adicionadas (estado segurado através de uma syscall bloqueante tem que ser liberado pelo `process_exit()`; o `probe()` espera a prontidão).

### Alterado
- `kernel/version.h` é `0.25.0-nightly`.
- `tools/prev/` agora guarda o snapshot da v0.24.1 (kernel + ramfs compilados da tag `v0.24.1` em um worktree limpo), então a entrada "previous release" do GRUB na próxima versão é a v0.24.1.

<!-- entry-sha256: 114776b9c71a0545 -->
## [0.24.1] - 2026-12-12 - Patch: auditoria da 0.24.0, CLAUDE.md em inglês

Nenhum comportamento do kernel ou do userland mudou. Este patch corrige documentação que a 0.24.0 (e, em dois casos, releases mais antigos) deixou desatualizada, e atualiza o snapshot do release anterior.

### Alterado
- O desenvolvimento mudou do Claude Code para o Claude Duet, e o projeto está em transição para ele. O `PROGRESS.md` diz isso para a próxima sessão.
- `tools/prev/` guarda o snapshot da v0.24.0 (kernel + ramfs compilados da tag `v0.24.0` em um worktree limpo), então a entrada "previous release" do GRUB nesta versão é a v0.24.0. O pacote da 0.24.0 tinha a v0.23.0 ali.
- O `CLAUDE.md` agora está em inglês, já que a regra do projeto desde a v0.10.1 diz que tudo que vai para commit tem que ser. Era o único arquivo grande ainda em português. Mesmas seções e regras, só o idioma mudou; os nomes de seção que outros arquivos citam mudaram junto (o `docs/syscalls.md` agora aponta para "End-of-phase conventions (syscall numbers)"). A própria regra agora diz que a documentação e este arquivo também são em inglês.
- Auditoria do resto do repositório atrás de português: `boot/linker.ld` (dois comentários) e `tools/readme.txt`, o `readme.txt` com que todo disco vazio começa (ele também listava só os comandos da Fase 7, e agora lista os atuais), foram traduzidos. Não sobrou mais nada: o texto acentuado que resta no `CHANGELOG.md` cita os antigos nomes de seção em português do `CLAUDE.md` em entradas passadas, e o `.claude/skills/de-ai-writing/` só usa acentos nos exemplos.
- `kernel/version.h` é `0.24.1`; a fase continua 24. O banner do README acompanha.

### Corrigido
- O `SECURITY.md` citava a `v0.21.0` como a versão suportada; não tinha sido atualizado desde a 0.21.0. Agora diz `v0.24.1`.
- `README.md`: a seção de build não listava `make test`, `make test-fast` nem `make run-net`, e a lista de estrutura não tinha `.github/workflows/test.yml`, `tools/ci_test.sh` nem `tools/prev/`. Tudo adicionado.
- `README.md` e `docs/setup.md` diziam que o kernel não pode fazer `exec()` a partir do FAT16 até a Fase 19. A Fase 19 está fechada; o texto agora diz o que funciona.
- O `docs/setup.md` não tinha seção sobre `make test`, `make test-fast` nem `make run-net`.
- O `docs/testing.md` dizia que o workflow de CI ainda não tinha rodado no GitHub. Ele roda em todo push para a `nightly` desde a 0.24.0.

<!-- entry-sha256: 197d217e2e68f67f -->
## [0.24.0] - 2026-12-12 - Fase 24: driver de rede e1000 e ping

### Adicionado
- **Rede: um driver Intel e1000 e uma pilha IPv4 mínima, o suficiente para responder ping e pingar (Fase 24).** Validado no QEMU pelos casos `net_ping_out`, `net_ping_in` e `net_malformed` da bateria. Endereçamento fixo, os padrões do modo usuário do QEMU: 10.0.2.15/24, gateway 10.0.2.2. Descrição completa em `docs/network.md`.
  - **Driver (24-A), `kernel/drivers/e1000.c/h`.** Acha o 82540EM (`8086:100E`, em uma tabela de IDs aceitos), liga Memory Space e Bus Master, mapeia a janela de registradores de 128 KB sem cache no kernel, reseta a placa com toda interrupção mascarada, lê o MAC (de `RAL0`/`RAH0`, ou da EEPROM via `EERD`), sobe o link e configura anéis RX e TX de 16 descritores em páginas do PMM. `e1000_send()` e `e1000_poll_rx()` movem quadros crus por polling. Toda espera tem timeout, e uma falha de init libera o que pegou, registrador de comando PCI incluído, e deixa o boot continuar sem rede. O driver fica com 11 páginas do PMM (44 KB).
  - **ARP (24-B), `kernel/net/arp.c/h`.** Um cache de 8 entradas com vida de 60 s (a entrada mais antiga é trocada quando cheio), `arp_lookup()` (só o cache), `arp_request()` (um who-has) e `arp_input()`, que confere os 28 bytes do ARP, responde um pedido pelo nosso IP com uma resposta unicast e aprende o remetente.
  - **IPv4 (24-C), `kernel/net/ip.c/h`.** `ip_input()` descarta, nesta ordem, um quadro com menos de 34 bytes, uma versão diferente de 4, IHL abaixo de 5 (opções são puladas), um comprimento total menor que o cabeçalho ou além do quadro, um checksum de cabeçalho ruim, qualquer fragmento e qualquer destino diferente de 10.0.2.15. `ip_next_hop()` (dentro de 10.0.2.0/24 ou o gateway) e `ip_send_to()` (TTL 64, sem fragmentação, payload de até 1480 bytes).
  - **ICMP (24-C), `kernel/net/icmp.c/h`.** Um echo request para nós recebe um echo reply com o mesmo id, seq e dados (conferido com 0 a 1472 bytes de dados). Um echo reply completa o ping pendente só se origem, id `0x424F`, seq e os 32 bytes de dados baterem todos; qualquer outra coisa é descartada.
  - `kernel/net/net.c`: o endereçamento, helpers big-endian, `net_checksum()` (RFC 1071), `net_is_local()` e `net_service()`, que esvazia os quadros recebidos, os despacha pelo ethertype e faz o ping pendente andar.
- `SYS_PING` (37), `nos_ping(ip, seq, timeout_ticks)` na libnos: um echo request, retorna o RTT em ticks ou -1 (sem placa), -2 (sem resposta ARP depois de 3 who-has com 500 ms de intervalo), -3 (timeout), -4 (outro ping pendente), -5 (falha no envio).
- Comando de shell `ping <a.b.c.d>`: quatro pedidos, `Reply from A: seq=N time=T ms` ou `Request timed out: seq=N`, depois `Packets: S sent, R received`. Listado no `help`, docs/shell.md e docs/quickstart.md.
- `pci_config_write32()`/`pci_config_write16()` (a escrita de 16 bits deixa o registrador de status em paz) e `pci_bar_size()` em `kernel/drivers/pci.c`.
- `make run-net` em `tools/Makefile`: `make run` mais um e1000 explícito em um backend user-mode e um dump de pacotes em `build/net.pcap`. O `make run` não mudou e já pega o e1000 padrão do QEMU.
- Bateria de testes headless no QEMU, `make test` (docs/testing.md). `tools/test/qemu_driver.py` (Python 3, só stdlib) inicia o QEMU com as flags do `make run` mas `-display none`, um socket QMP, a porta serial em um arquivo e um pcap do e1000. Ele digita no shell com `send-key` do QMP, lê a tela em 0xB8000, põe um timeout rígido em toda espera e guarda os logs de um caso que falha. `tools/test/netpkt.py` monta e interpreta quadros Ethernet, ARP, IPv4 e ICMP e deixa um caso injetar quadros crus pelo netdev `dgram` do QEMU. Dez casos: `boot_ok`, `selftest`, `pmm_leak`, `net_ping_out`, `net_ping_in`, `net_malformed`, `ata_timeout`, `boot_flake` (uma falha intermitente conhecida, abaixo), `safemode` (a entrada Safe Mode do GRUB, depois cada tela do Safe Mode e o shell restrito dirigidos tecla por tecla) e `prev_release` (a entrada de release anterior do GRUB inicia a v0.23.0 até o shell). O `make test` compila no próprio `build-test/` e nunca toca no `build/`; `make test-fast` adiciona `-icount` (rápido, não fiel); `make test CASE=selftest RUNS=N` roda o selftest em N VMs novas e salva o estado do convidado das execuções lentas.
- CI: `.github/workflows/test.yml` roda `make test` nos pushes para `nightly` (`tools/ci_test.sh`, na imagem `randomdude/gcc-cross-i686-elf`). Não é um check obrigatório.
- Rede de segurança do `ata_wait_irq()` (`kernel/drivers/ata.c`): a espera desiste depois de 500 ticks (5 s), registra `[ATA] IRQ timeout: <read|write|flush> after N ticks` na porta serial, faz soft reset do canal (um disco deixado em BSY ou DRQ ignora todo comando novo, então uma IRQ perdida deixaria o disco morto até reiniciar) e retorna erro. O processo que espera dorme com o timeout como tick de despertar, então o timer o acorda se a IRQ não acordar. Verificado pelo caso `ata_timeout`, que mascara a IRQ14 pelo monitor do QEMU.
- `tools/Makefile`: o alvo `user` repassa `BUILD` para `user/`, então a árvore inteira pode ser compilada em outro lugar com `make BUILD=...`. O `.gitignore` ignora `*.img` e `*.iso` (`tools/prev/ramfs.img` continua rastreado).
- Documentação: `docs/network.md`; novas seções em `docs/pci.md`, `docs/memory.md` (mapeamentos do kernel acima de 8 MB), `docs/scheduler.md` ("Idle loop"), `docs/filesystem.md` (o timeout ATA) e `docs/testing.md` (a bateria). O CLAUDE.md torna o `make test` parte da Definition of Done.

### Alterado
- A pilha de rede roda no loop ocioso do kmain (`net_service()` depois de `scheduler_run_once()`), que o timer nunca preempta para um processo, então nada nela tem lock. Um processo em `SYS_PING` só coloca um pedido em um bloco de estado e lê o resultado, sob `irq_save()`/`irq_restore()`, dormindo um tick entre leituras. A IRQ do e1000 continua mascarada.
- `vmm_create_directory()` copia toda PDE de kernel presente naquele momento, não só as PDE 0/1, então os mapeamentos de kernel feitos no boot acima de 8 MB (os registradores do e1000) chegam a todo processo. `process_fork()` pula PDEs sem `VMM_USER`, e `vmm_map_user_page_flags()` recusa um endereço cuja PDE é de kernel.
- O PMM livre depois do boot é 3756 KB: as 11 páginas do driver e uma quarta página para o shell, cujo código do `ping` levou o `shell.elf` de 10642 para 12290 bytes. Pingar não aloca nada.
- `tools/prev/` agora guarda o snapshot da v0.23.0 (kernel + ramfs compilados da tag `v0.23.0` em um worktree limpo), então a entrada "previous release" do GRUB nesta versão é a v0.23.0.
- `kernel/version.h` é `0.24.0`, fase `24` "e1000 network driver and ping"; o banner do README, a tabela de fases e a lista de documentação acompanham, e o ROADMAP.md marca a Fase 24 e as 24-A a 24-C como concluídas.

### Corrigido
- O loop ocioso perdia despertares (`kernel/main.c`, `kernel/scheduler.c`): ele não verificava nada e parava com as interrupções ligadas, então um processo acordado por uma IRQ entre o bloqueio e o `hlt` (uma conclusão ATA, quase sempre) esperava o próximo tick do PIT, e o loop também parava depois de rodar um processo enquanto outros estavam READY. Agora ele verifica `scheduler_has_ready()` com as interrupções desligadas e roda `sti; hlt` como uma única instrução asm só quando nada está READY. Selftest headless: de ~120 s para ~7 s. A mesma janela de verificar e depois `hlt` foi fechada nos `read_key()`s do Safe Mode, em `keyboard_getchar()` e em `timer_sleep()` (esses só podiam somar até um tick de latência).
- `kernel/drivers/ata.c`: `g_irq_fired` agora é zerado antes do `outb(REG_CMD)` para leitura, escrita e flush (era zerado depois, para leitura e flush), então uma IRQ de conclusão levantada logo depois de o comando ser escrito não pode mais ser apagada e deixar o `ata_wait_irq()` bloqueado para sempre. `ata_wait_irq()` usa `irq_save()`/`irq_restore()` em vez de um `cli`/`sti` cru.
- `timer_poll_delay_ms()` esperava metade do pedido: o canal 0 roda no modo 3 (onda quadrada), em que o contador dá a volta duas vezes por período de 10 ms, e ele contava uma volta. Agora conta duas. A tela vermelha do tratador de crash e a espera antes do reset (`kernel/crashdump.c`) usam essa função, e agora duram o que está documentado.
- `pt_next` em `kernel/memory/vmm.c` começava em cima das duas tabelas de páginas do mapa de identidade, então a primeira tabela de páginas nova do kernel teria sobrescrito o mapa de 0–4 MB. Nada chegou a isso até o mapeamento do e1000, o primeiro mapeamento do kernel fora de 0–8 MB.

### Problemas conhecidos
- O `probe()` em `kernel/drivers/ata.c` às vezes diz "no disk" no boot: uns 3% dos boots headless, mais com o host ocupado, também na v0.23.0. O caso `boot_flake` está marcado como falha esperada até ser corrigido (`docs/TODO.md`).
- A rede faz um ping por vez (um segundo chamador recebe -4), o RTT tem a resolução de 10 ms do PIT, não se enviam erros ICMP e fragmentos são descartados. O e1000 do QEMU segura os quadros recebidos por cerca de 1 s depois que o receptor é ligado, então um ping digitado logo depois do boot pode precisar de um segundo who-has. Detalhes em `docs/network.md`, "Limits".
- Os problemas mais antigos listados no `docs/TODO.md` continuam abertos: travamentos do selftest vistos só antes da correção do loop ocioso (nenhum desde então, em 280 execuções), um processo ATA em espera obsoleto depois que um processo é morto no meio de um comando, um filho reservado que fica bloqueado se o pai morre primeiro, um possível vazamento de quadro no `elf_load()` e 44 bytes de heap do kernel perdidos quando o `selftest` é morto durante "file create".

<!-- entry-sha256: c5f888aa2eea2dbd -->
## [0.23.0] - 2026-10-02 - Fase 23: liberação de memória de processos

### Adicionado
- **O diretório de páginas e as tabelas de páginas de um processo são liberados quando ele sai (Fase 23-B).** Até agora o `process_exit()` liberava as páginas de dados do usuário (desde a Fase 21), mas mantinha o diretório de páginas e todas as tabelas de páginas do processo, 3 a 4 páginas por processo, então cada `run`, `fork()` e `exec()` que terminava tirava memória do pool para sempre. O novo `vmm_destroy_directory()` em `kernel/memory/vmm.c` faz toda a desmontagem em uma única seção com interrupções desligadas:
  1. Se o diretório que está sendo liberado é o carregado no CR3, ele carrega o diretório do kernel primeiro. Esse diretório tem as mesmas PDE 0 e 1 (o mapa de identidade de 0–8 MB), então um processo que está saindo continua rodando na própria pilha estática de kernel até o `scheduler_yield()`, e só perde o mapeamento de usuário.
  2. Para cada PDE a partir da 2 com `VMM_USER`, ele tira uma referência de cada página de usuário presente e libera a tabela de páginas. Uma página ainda compartilhada em copy-on-write com outro processo continua alocada até o último dono soltar.
  3. Libera a página do diretório.
  - As PDE 0 e 1 apontam para as duas tabelas estáticas de páginas do kernel, que todo diretório compartilha; elas nunca são tocadas, e uma PDE sem `VMM_USER` é pulada. O próprio diretório do kernel e o 0 são recusados.
  - Não há estado zumbi nem coletor adiado, porque a pilha de kernel é um vetor estático por slot e nada mais precisa sobreviver à saída. O `process_exit()` copia e zera o `cr3`, libera o diretório e marca o slot como livre na mesma seção, então uma segunda saída do mesmo processo encontra o slot livre e não faz nada.
  - Um processo morto enquanto estava bloqueado em `waitpid`, um pipe ou um comando ATA nunca é escalonado de novo, então nada percorre o diretório liberado dele.
- Testes 33 e 34 do selftest (34 no total, eram 32): 30 ciclos de `fork()`+exit (cada filho força uma cópia copy-on-write) e 20 ciclos de `exec()`+exit do `cat` têm que deixar a contagem de páginas livres do PMM exatamente onde estava.
- `pmm_free_page()` de uma página que não está alocada (já livre, ou fora do intervalo) imprime `pmm: ERROR free of a page that is not allocated (double free?): 0x...` na porta serial. Antes retornava sem dizer nada. Nada mais muda nesse caso.
- Documentação: "Freeing a process's address space" e "Double frees" em `docs/memory.md`, "Exit and the CR3 in use" em `docs/scheduler.md`, testes 33 e 34 em `docs/testing.md`.

### Alterado
- Os caminhos de falha de `fork()` e `exec()` (carga do ELF, pilha de usuário, sem slot livre) liberam o diretório montado pela metade, as tabelas de páginas e as páginas já mapeadas. Antes vazavam.
- `sys_kill()` do próprio pid do chamador agora sai da CPU como o `sys_exit()`. Antes voltava para o modo usuário, o que só funcionava porque o diretório vazava.
- ROADMAP.md: a Fase 23 e as subfases 23-A a 23-C estão marcadas como concluídas. A nota anterior de que a Fase 23 consertaria o desenho do heap/mapa de identidade estava errada: o heap fixo de 256 KB do kernel, o limite de 192 KB para programas no FAT16 que vem dele e o jeito como o kernel só chega aos quadros físicos pelo mapa de identidade de 0–8 MB não foram mexidos. Esse trabalho não tem fase marcada e precisa acontecer antes do port do DOOM (Fase 31). ROADMAP.md, `PROGRESS.md` e `docs/memory.md` agora dizem isso.
- `docs/kernel.md`, `docs/testing.md`, `docs/security.md` e `docs/pipes.md` não descrevem mais o vazamento do diretório como existente, e `docs/kernel.md` aponta para a Fase 28 (não 23) para a depreciação de syscalls.
- `tools/prev/` agora guarda o snapshot da v0.22.1 (kernel + ramfs compilados da tag `v0.22.1` em um worktree limpo), então a entrada "previous release" do GRUB nesta versão é a v0.22.1.
- `kernel/version.h` é `0.23.0`, fase `23` "process memory release"; o banner do README e a tabela de fases acompanham.

### Problemas conhecidos
- Quatro problemas mais antigos estão registrados no `docs/TODO.md` e não foram corrigidos. O primeiro, visto ao validar este release: depois de matar o `selftest` com Ctrl+C durante o teste "file create", o heap do kernel encolheu 44 bytes (de 229344 B para 229300 B) e ficou assim; a causa não é conhecida. Os outros três foram achados durante este trabalho: um processo morto no meio de um comando ATA deixa um ponteiro de espera obsoleto em `kernel/drivers/ata.c` (pode acordar o processo errado se o slot for reusado, e o gate do ATA nunca é liberado se o processo o segurava); um filho reservado por `fork()` ou `SYS_EXEC_PIPE` fica bloqueado para sempre se o pai for morto antes de deixá-lo pronto; `elf_load()` vazaria um quadro se dois segmentos de um programa dividissem uma página, o que nenhum programa da árvore faz.

<!-- entry-sha256: 8e835caeb0778a2c -->
## [0.22.1] - 2026-10-02 - Patch: corrida na saída do console corrigida

### Corrigido
- **Corrida na saída do console, achada ao validar a Fase 22.** Digitar no shell enquanto um programa `run` em segundo plano continuava imprimindo corrompia a tela: caracteres perdidos ou dobrados, o nome de um comando embaralhado e, no pior caso, o que parecia um comando rodando de novo sozinho.
  - Causa: `vga_putchar()`, `vga_clear()` e `vga_set_cursor()` em `kernel/drivers/vga.c` liam e escreviam `term_col`, `term_row` e o buffer VGA sem nada impedindo uma preempção. Qualquer processo chega neles por `SYS_WRITE` (incluindo o eco de teclas do shell), `SYS_CLEAR` e `SYS_GOTOXY`. Um tick do timer no meio de uma escrita deixava esse estado compartilhado meio atualizado para o próximo processo que rodasse. Um tick dentro do loop de cópia de umas 2000 células do `vga_scroll()` podia rasgar um scroll inteiro, duplicando ou perdendo uma linha; era esse o sintoma do "comando rodou de novo sozinho".
  - O buffer de linha do shell e o buffer circular do teclado foram conferidos e não têm nada a ver: o primeiro é privado de cada processo e o segundo tem um produtor e um consumidor.
  - Correção: o corpo inteiro de cada uma das três funções agora roda entre `irq_save()` e `irq_restore()`, o mesmo padrão que o `fat16.c` usa. Isso é seguro aqui porque nada no `vga.c` espera uma IRQ, diferente da E/S de disco.
  - Sem mudança: dois processos que imprimem ao mesmo tempo ainda intercalam a saída linha a linha, e o eco do que você digita se mistura com a saída de outro processo. É assim que um terminal compartilhado se comporta. Os buffers do FAT16 segurados através de escritas bloqueantes no disco (lock planejado para a Fase 29) são um problema separado e não foram mexidos.

### Adicionado
- Teste 32 do selftest (32 testes no total, eram 31): quatro filhos e o pai escrevem uns 4000 bytes cada um ao mesmo tempo, o que força a corrida acima. Nenhuma syscall lê a tela de volta, então o teste confere o que dá: todo filho é colhido e uma syscall sem relação continua se comportando normalmente depois.
- Um teste manual em `docs/testing.md`: digite um comando enquanto o `run selftest` ainda está imprimindo e confira no olho que nenhuma linha é duplicada ou perdida e nenhum comando roda duas vezes.

### Alterado
- `kernel/version.h` subiu para `0.22.1` (PATCH: sem fase nova, `BOOLEOS_PHASE` continua `22`); o banner do README acompanha.
- `docs/hal.md` e `PROGRESS.md` descrevem a seção com interrupções desligadas em `vga.c`; o problema conhecido sobre digitar enquanto um programa imprime saiu do `docs/TODO.md`.

<!-- entry-sha256: 49211af4fe9065fc -->
## [0.22.0] - 2026-09-28 - Fase 22: unlink()/rmdir()

### Adicionado
- **`unlink()`/`rmdir()` (Fase 22).** `fat16_unlink()`/`fat16_rmdir()` marcam o dirent com `0xE5` e liberam a cadeia de clusters em toda cópia da FAT, primeiro o dirent e depois a FAT (um crash entre os dois perde espaço, nunca deixa uma entrada viva apontando para clusters liberados). O `rmdir` recusa um diretório não vazio (não é recursivo), e os dois recusam um arquivo aberto em qualquer processo vivo ou um diretório que seja o cwd de qualquer processo, verificado por um callback `fat16_busy_fn` para que o `fat16.c` continue sem saber de processos. `SYS_UNLINK` (35) e `SYS_RMDIR` (36); wrappers na libnos `nos_unlink()`/`nos_rmdir()`. Liberar e alocar clusters da FAT agora rodam com as interrupções desligadas (E/S de disco não pode: `ata_wait_irq()` bloqueia esperando a IRQ com as interrupções ligadas).
- Testes 25 a 31 do selftest (31 no total, eram 24): `unlink()` de um arquivo e um segundo `unlink()` falhando, `unlink()` recusando um arquivo aberto e depois funcionando depois do close, `rmdir()` de um diretório vazio e um segundo `rmdir()` falhando, `rmdir()` recusando um diretório não vazio e depois funcionando quando esvaziado, `unlink()`/`rmdir()` recusando o tipo errado e a raiz/`.`/`..`, `rmdir()` recusando um diretório que é o cwd de um processo vivo (o próprio incluído), e uma limpeza contada que apaga todo arquivo e diretório que a bateria criou. A antiga nota `[INFO]` sobre arquivos deixados no disco sumiu.
- Documentação da fase: uma seção "Deleting files and directories" em `docs/filesystem.md` (os passos de exclusão, por que o dirent é escrito antes da FAT, as checagens de uso e a corrida de setor de diretório deixada aberta como dívida da Fase 29, com um caso reproduzido: dois `run selftest` ao mesmo tempo podem falhar a limpeza, embora nomes de teste compartilhados e a recusa por cwd possam causar isso sozinhos, então não é prova da corrida por si só); linhas 35/36 de `docs/syscalls.md`; `docs/sdk.md` lista os novos wrappers.
- `SECURITY.md` (raiz do repositório, o arquivo que a aba Security do GitHub mostra): versões suportadas (só a tag mais recente, `v0.21.0` na época), como relatar uma vulnerabilidade (e-mail `theshannondev@gmail.com`, melhor esforço, sem SLA, sem recompensa, o recebimento do relato é confirmado) e uma seção "Phase 21: Copy-on-write fork() hardening" (contagem de referências por página, `user_kptr_write()` quebrando o copy-on-write antes de escritas do kernel, `CR0.WP`, limites conhecidos). O material das Fases 14 e 19 fica em `docs/security.md` e é linkado, não copiado.

### Alterado
- `sys_kill()` agora fecha os fds e pontas de pipe do processo morto antes do `process_exit()` (antes só o `sys_exit()` fazia), então o `unlink()` não recusa mais um arquivo para sempre só porque o processo que o tinha aberto foi morto em vez de sair.
- Dois problemas conhecidos achados ao validar esta fase, registrados e não corrigidos: dois `run selftest` simultâneos podem falhar o teste de limpeza (30/31, causa não isolada, veja `docs/filesystem.md`); digitar no shell enquanto um programa `run` ainda está imprimindo embaralha a entrada (caracteres perdidos/dobrados, um comando rodando de novo sozinho; o `run` não espera o programa, então a leitura de linha do shell e a saída do programa rodam ao mesmo tempo), registrado em `docs/TODO.md`.
- `CLAUDE.md`, "Regra de push": uma linha de escopo deixa explícito que a seção (incluindo a exceção de só documentação) só decide o que justifica um push para a `main`; a `nightly` sempre recebe push no fim de uma unidade de trabalho concluída ou de uma sessão, inclusive só de documentação. O único item que se referia à `nightly` entre parênteses agora diz corretamente `main`.
- `docs/security.md`: a nota curta da Fase 21 virou uma seção completa, "Copy-on-write fork() and memory safety (Phase 21)", e o bloco "Relevant files" lista os arquivos da Fase 21.
- A linha 25 de `docs/syscalls.md` não descreve mais o `fork()` como "not copy-on-write" (desatualizado desde a Fase 21).
- `tools/prev/` agora guarda o snapshot da v0.21.0 (kernel + ramfs compilados da tag `v0.21.0` em um worktree limpo), então a entrada "previous release" do GRUB nesta versão é a v0.21.0.

<!-- entry-sha256: 13f10396c6ac04ac -->
## [0.21.0] - 2026-09-27 - Fase 21: fork() com copy-on-write

### Adicionado
- **`fork()` com copy-on-write (Fase 21).** O `process_fork()` não copia mais as páginas do pai. Cada página de usuário é mapeada no filho no mesmo quadro físico, uma página gravável vira somente leitura com o novo bit de PTE `VMM_COW` (bit 9, um dos bits que a CPU deixa para o SO) nos dois processos, e a contagem de referências do quadro sobe um. A entrada de TLB do pai é descartada com `invlpg` logo depois que a PTE dele muda. A passada inteira roda com as interrupções desligadas. Uma página que já era somente leitura sem `VMM_COW` continua somente leitura nos dois, e uma escrita nela ainda é uma falha de verdade.
- Contagem de referências por página no PMM (`pmm_refcount[]`, um `uint16_t` por página, 4 KB em `.bss`; `PROCESS_MAX` é 16, e uma checagem em tempo de compilação quebra o build se ele chegar ao limite do tipo). Toda alocação começa em 1; `pmm_page_ref()` soma um, e `pmm_free_page()` agora tira um e devolve a página ao pool só em 0. Uma página mapeada sem contagem (reservada com `pmm_mark_used()`) conta como tendo um dono, então compartilhá-la nunca a faz parecer livre. Alocação, referência e liberação rodam com as interrupções desligadas.
- `vmm_cow_break()`: torna uma página copy-on-write gravável de forma privada. O último dono recebe a página de volta gravável no lugar, sem cópia; qualquer outro dono ganha uma cópia nova e solta a referência à compartilhada. O tratador de page fault o chama para uma escrita em uma página presente (`exception_handler()`, bits 0 e 1 do código de erro) e retorna para a CPU repetir a escrita; sem memória para a cópia, a falha segue o caminho fatal como antes.
- Escritas do kernel na memória do usuário (`copy_to_user()`, `SYS_GETARG`) passam por um novo `user_kptr_write()` que quebra o copy-on-write primeiro. O kernel escreve por endereços físicos, então a PTE somente leitura sozinha não o impediria de escrever em um quadro que outro processo ainda mapeia.
- `SYS_PAGEREF` (34) / `nos_pageref(addr)`: contagem de referências da página por trás de um endereço de usuário (1 = privada, N = compartilhada por N processos), para testes.
- `kernel/irq.h`: `irq_save()`/`irq_restore()`, tirados de `process.c` e compartilhados com `pmm.c`/`vmm.c`.
- Testes 22 a 24 do selftest (24 testes no total): escritas do pai e do filho ficam privadas nas duas ordens, com a contagem em 2 depois do `fork()` e 1 depois da primeira escrita; três gerações dividem uma página e a contagem vai 3 → 2 → 1 conforme o mais novo e depois o do meio saem sem escrever, com o conteúdo da página intacto; quatro filhos reescrevem quatro páginas compartilhadas por uns 300 ms cada sob preempção do timer, e o pai termina com o próprio conteúdo e contagem 1 em toda página.
- Documentação da fase: uma seção "Copy-on-write fork()" em `docs/memory.md` (o bit `VMM_COW`, a contagem de referências, o que o `fork()` e o tratador de page fault fazem, `CR0.WP`, o que o `process_exit()` libera e o que ainda vaza), `SYS_PAGEREF` em `docs/syscalls.md` e atualizações em `docs/scheduler.md`, `docs/security.md` e `docs/testing.md` (testes 22 a 24, 24 testes no total).
- `.claude/skills/de-ai-writing/`: skill de projeto para reescrever texto sem os sinais de escrita de IA catalogados no guia "Signs of AI writing" da Wikipedia (`SKILL.md` com o fluxo, `references/signs.md` com o catálogo completo e uma correção para cada sinal). O `CLAUDE.md` ganha uma seção exigindo que o texto público (README, CHANGELOG, CONTRIBUTING, comentários de código, posts em redes, templates de issue) passe por ela; fatos, números e afirmações não mudam. O scanner opcional `scripts/check_ai_signs.py` não foi adicionado; a passada manual sobre `references/signs.md` é o plano B. Ainda não foi rodada sobre a documentação existente.
- Templates de issue do GitHub em `.github/ISSUE_TEMPLATE/` (relato de bug, pedido de recurso, relato de boot/compatibilidade).
- `CONTRIBUTING.md`: guia de contribuição com a política de pull requests. PRs têm que ser gerados por IA, e o commit tem que provar isso com um trailer `Co-Authored-By` citando a ferramenta de IA (o Claude Code adiciona sozinho); PRs sem o trailer são fechados, e código que parece escrito à mão apesar dele volta para ser refeito. Também lista o que ler antes de abrir um PR (`CLAUDE.md`, `ROADMAP.md`), a expectativa de compilar e iniciar localmente e que tipos de contribuição são bem-vindos.

### Alterado
- O `process_exit()` agora solta a referência do processo que sai a cada uma das páginas de usuário dele, então uma página é liberada quando nenhum processo a mapeia mais (a parte de páginas de dados do ROADMAP 23-A/23-C, puxada para a Fase 21). O diretório de páginas e as tabelas de páginas ainda vazam (23-B). A liberação, o zerar do `cr3` e a marcação do slot como livre acontecem em uma única seção com interrupções desligadas, e um slot pego por `fork()`/spawn começa com `cr3 = 0`, então matar um processo montado pela metade nunca percorre o diretório do ocupante anterior.
- CR0.WP é ligado junto com a paginação, então uma escrita no ring 0 através de uma PTE de usuário somente leitura gera falha (e é resolvida se for copy-on-write) em vez de escrever no quadro compartilhado.
- `vmm_map_user_page()` agora é um wrapper sobre `vmm_map_user_page_flags()`; novo `vmm_get_user_pte()`.
- ROADMAP.md: a Fase 26 ganha a subfase 26-E (driver de teclado USB HID), e o evento de entrada canônico, que era a 26-E, vira 26-F e se chama **Deflection**; a Fase 27 é dividida em 27-A **Cathode** (API gráfica / driver de framebuffer) e 27-B **Raster** (lançador/grade, a GUI entregue na fase, em cima do Cathode).
- `tools/prev/` agora guarda o snapshot da v0.20.1 (kernel + ramfs compilados da tag `v0.20.1`), então a entrada "previous release" do GRUB na próxima versão é um release de verdade.
- ROADMAP.md: a Fase 21 está marcada como fechada; as partes de páginas de dados da 23-A e 23-C estão marcadas como feitas no trabalho da Fase 21.
- `kernel/version.h` subiu para `0.21.0`, fase `21` "Copy-on-write fork()".

### Corrigido
- O `make test-elf` falhava no programa que carregasse por último depois que o `selftest.elf` cresceu (os novos buffers de teste alinhados em página): o `tools/test_elf_load.c` nunca desmapeava as páginas e os buffers de imagem das cargas anteriores, e as milhares de cargas de fuzzing esgotavam o espaço de `mmap` de 32 bits do host. Agora cada carga é liberada antes da próxima. O carregador ELF do kernel não tinha nada a ver.
- `CONTRIBUTING.md`: removida uma referência a um componente (`cathode_host`, SDL2) que não existe no kernel do BooleOS.
- Links do repositório em `README.md`, `docs/quickstart.md` e `docs/setup.md` (página de releases, link do código, URL do `git clone`) agora apontam para `github.com/BooleSystems/BooleOS`; ainda tinham o caminho de antes da mudança.

<!-- entry-sha256: bb97f4bb4eff5345 -->
## [0.20.1] - 2026-09-25 - Patch: o argumento de boot `debug` funciona; renomeação para BooleOS e mudança de repositório

### Adicionado
- ROADMAP.md: nova subfase 26-E (`input_event_t` canônico unificando a entrada PS/2 e USB HID), fechando a Fase 26.
- Tags de release para todas as versões deste registro: da `v0.2.0` à `v0.16.0` foram criadas retroativamente (anotadas, no commit que fechou cada versão, com a data original do commit), juntando-se às `v0.0.1`, `v0.1.0` e `v0.17.0`–`v0.20.0` que já existiam. Todas as 26 tags `v0.0.1`–`v0.20.0` agora existem.
- Pacotes de release retroativos para `v0.0.1`–`v0.20.0`, cada um compilado a partir de um checkout limpo da sua tag: a ISO inicializável (com o nome que o build produzia, `nullos.iso`), um `disk.img` FAT16 vazio para as versões que têm um (0.10.0 em diante), um `README.txt` por versão que descreve o que aquela ISO específica faz e como rodá-la no QEMU, a documentação original daquela versão sem mudança e uma tradução para inglês da documentação das versões em português (0.0.1–0.10.0).

### Alterado
- **Projeto renomeado de NullOS para BooleOS.** O nome antigo era genérico demais e já saturado no GitHub (vários projetos sem relação chamados "NullOS"). O novo nome faz referência a George Boole e à álgebra booleana, a base matemática de todo circuito digital.
  - A prosa e o texto da interface (banner de boot, logo ASCII, `fetch`, entradas do GRUB, README, ROADMAP, `docs/*.md`, `CLAUDE.md`) agora dizem "BooleOS".
  - Macros/prefixos `NULLOS_*` -> `BOOLEOS_*` (`kernel/version.h`, variáveis de ambiente de build, `@BOOLEOS_VERSION@` em `tools/grub.cfg.in`).
  - Artefatos de build: `nullos.elf` -> `booleos.elf`, `nullos.iso` -> `booleos.iso`, `/boot/prev-booleos.elf`, zip de release `booleos-X.Y.Z.zip`, rótulo de volume FAT `BOOLEOS`; `user/lib/nullos.{c,h}` -> `user/lib/booleos.{c,h}`; `tools/prev/nullos.elf` só renomeado (o conteúdo do snapshot v0.20.0 não foi tocado).
  - Mantidos de propósito: o prefixo de API `nos_*`/`libnos`/`nosstdio`, os links do repositório dentro da documentação (ainda precisam ser apontados para o novo local do repositório), o `NULL` do C e o termo "null-terminated", e as entradas históricas deste registro.
- Repositório movido para a organização BooleSystems (`github.com/BooleSystems/BooleOS`); o histórico do projeto e as tags foram junto.
- Atribuição de copyright e licença atualizada para refletir o mantenedor atual.
- Histórico do Git reescrito para a mudança: a identidade de autor, committer e tagger, o detentor do copyright em `LICENSE` e os links do repositório na documentação histórica foram normalizados. Todo hash de commit mudou, então hashes citados em notas ou issues antigas não resolvem mais; as mensagens de commit, datas e nomes de tags não mudaram em substância.
- O `.gitignore` ganha `*.log` (logs seriais capturados à mão com `make run ... | tee boot_serial.log` não devem ser rastreados; veja Removido).
- `kernel/version.h` subiu para `0.20.1` (PATCH: sem fase nova, só a correção do argumento de boot `debug` abaixo); o banner do README acompanha.

### Corrigido
- **O argumento de boot `debug` da entrada "serial debug mode" do GRUB não fazia nada.** O GRUB o passava e o kernel podia ler a linha de comando, mas nenhum código jamais procurava por ele, então aquela entrada iniciava exatamente como a padrão. O `hal_boot_init()` agora liga uma flag global, `g_debug_boot`, quando a palavra `debug` está na linha de comando. Enquanto está ligada, o `kmain` escreve detalhes `[DEBUG]` extras só na porta serial (nada muda na tela): a linha de comando e o mapa de memória do bootloader região por região, os valores de configuração de boot que decidem o Safe Mode (`fail_count`, limite, flag `safemode`, crash pendente) e uma linha por etapa do boot (ATA, config de boot, PMM, paginação, heap, escalonador, FAT16, PCI, ramfs/shell) com a contagem de ticks do PIT. Sem subsistema novo, sem alocação. Sem o argumento, a saída do boot não muda. Docs: `docs/setup.md` ("Debug via serial"), `docs/quickstart.md`, `docs/safemode.md`.

### Removido
- `kernel/main.c.save`: um arquivo de backup de editor que tinha ido para commit por engano.
- `tools/boot_serial.log`: uma transcrição serial de 491 linhas capturada à mão ao testar o tratador de crash da v0.20.0, que foi para commit por engano no polimento daquela versão; não é mais rastreada agora que o `.gitignore` exclui `*.log`.
- Uma tag `Untagged` perdida (sobra de um release em rascunho) que não correspondia a nenhuma versão.

<!-- entry-sha256: 5ecea46838deda15 -->
## [0.20.0] - 2026-09-20 - Fase 20: o tratador de crash leva ao Safe Mode

### Adicionado

- **Um crash reinicia no Safe Mode.** Uma exceção de CPU não tratada terminava
  em uma tela vermelha e um loop de `hlt`; agora o `exception_handler()` salva um
  registro do crash no setor de configuração de boot (LBA 1, o mesmo do
  `boot_fail_count`), mostra a tela vermelha por uns 3 s e reseta a máquina (o
  pulso no 8042 e, se ele não responder em uns 0,5 s contados no PIT cru, um
  triple fault). O próximo boot vai direto para o Safe Mode com um banner de
  crash (`system crashed: #PF Page
  Fault at EIP 0x...`) e um novo item de menu "6. View last crash details"
  (exceção, EIP, código de erro, CR2 e flags decodificadas para um page fault,
  uptime). O registro (chaves `crash_pending`, `crash_type`, `crash_eip`,
  `crash_err`, `crash_cr2`, `crash_ticks`) é reconhecido pelo "Reboot normally" e
  removido depois do próximo boot normal completo, então entrar e sair do Safe
  Mode nunca o perde. Um crash que não pôde ser salvo (sem disco ainda, sem setor
  de configuração) para com a tela legível, como antes, em vez de reiniciar. Uma
  segunda exceção durante o tratamento pula o dump e vai direto para o reset. O
  novo `kernel/crashdump.c/h` guarda o formato do registro e a lógica de
  salvar/carregar/limpar.
- O caminho de salvamento não depende de nada que possa estar quebrado: E/S ATA
  só por polling (`ata_crash_read_sector`/`ata_crash_write_sector`, `block_*_polled()`
  no HAL; sem lock, sem IRQ, sem escalonador, esperas limitadas, soft reset de um
  canal deixado no meio de um comando), um buffer estático, sem heap. Novas
  funções `bootcfg_buf_*` (o armazenamento de texto em um buffer explícito,
  números hex, `bootcfg_remove()`), `timer_poll_delay_ms()` (novo
  `kernel/timer.c/h`), `power_reboot_request()` (separada de `power_reboot()`),
  `exception_name()`.
- Um rastro temporário, só na serial, de cada passo do `probe()` do ATA
  (`[ATADBG]`, marcado `TEMP-DEBUG(ata-probe)` em `kernel/drivers/ata.c`) fica no
  kernel para pegar o raro "no disk" intermitente no boot (veja `PROGRESS.md`);
  escreve só na porta serial.
- **Comando de shell `crash <de|pf|gpf>`**, uma ferramenta de debug que causa uma
  falha de propósito (#DE, uma leitura de `0xDEADBEEF`, #GP) para o fluxo inteiro
  poder ser testado de forma repetível com `make run-reboot-test`. Documentado em
  `docs/safemode.md`.
- `tools/boot_serial.log`: uma transcrição serial capturada à mão do comando
  `crash` exercitando os três tipos de falha, adicionada à árvore durante os
  testes desta fase e depois descoberta como commit por engano (removida na
  0.20.1).

### Alterado

- **Roadmap renumerado:** a fase do tratador de crash pegou o número 20, então
  toda fase planejada depois dela subiu um (o `fork()` copy-on-write agora é 21,
  `unlink()` 22, liberação de memória 23, `e1000` 24, AHCI 25, xHCI 26,
  framebuffer/GUI 27, depreciação de syscalls 28, segunda auditoria 29,
  polimento 30, o port do DOOM 31). As referências em `ROADMAP.md`,
  `PROGRESS.md`, na documentação e nos comentários do código foram atualizadas;
  entradas antigas do CHANGELOG mantêm os números da época.
- `power_reboot()` foi dividida: `power_reboot_request()` só pulsa a linha de
  reset.
- Documentação: `docs/safemode.md` (o tratador de crash, o formato do registro, o
  fluxo, como testar), `docs/kernel.md`, `docs/hal.md` (a E/S de bloco por
  polling), `docs/shell.md` (`crash`), `docs/testing.md` (o teste manual de
  crash), `docs/setup.md` (`make run-reboot-test` para o teste de crash) e o
  README.

<!-- entry-sha256: 0420fa271fe0f626 -->
## [0.19.0] - 2026-09-20 - Fase 19: SDK / experiência de desenvolvimento de apps

### Adicionado

- **O `exec()` roda programas do FAT16**, não só do ramfs embutido na ISO. O
  programa é achado com `vfs_open()`, a mesma busca que todo open de arquivo usa:
  o ramfs primeiro (então um arquivo do disco nunca pode encobrir um programa do
  sistema), depois o FAT16 resolvido contra o cwd do chamador, então
  `run dir/prog.elf` funciona. Um programa do FAT16 é lido do disco inteiro pelo
  tamanho da entrada de diretório (no máximo 192 KB) em um buffer temporário do
  heap, carregado e liberado; o caminho do ramfs continua sem cópia. Sem mudança
  no formato em disco.
- **SDK para escrever programas de fora da árvore do kernel:** `sdk/hello.c` (o
  modelo) e `sdk/Makefile`, que compila todo `*.c` em `build/<name>.elf`
  reaproveitando as próprias flags de compilador, o script de linker
  (`user/link.ld`) e os fontes de biblioteca do sistema, e `make inject
  PROG=<name>` para copiar o resultado para `build/disk.img` sem recompilar a
  ISO. Novo guia `docs/sdk.md` para quem escreve um programa (regras, build, como
  rodar, a biblioteca, `printf`).
- **Família `printf` na libnos** (`user/lib/nosstdio.c`, 253 linhas novas):
  `printf`, `vprintf`, `sprintf`, `snprintf`, `vsnprintf` com os nomes padrão da
  libc: `%d %i %u %x %X %c %s %p %%`, flags `- 0 + space`, largura e precisão
  (também `*`), `h`/`hh`/`l`. Sem ponto flutuante, sem 64 bits, sem `#`. Um
  objeto separado linkado só nos programas que o usam.
- **`make test-elf`** (`tools/test_elf_load.c`, 151 linhas novas): um teste no
  host do `kernel/elf.c` real em todo programa de usuário compilado, mais
  truncamento, fuzzing de cabeçalho e cabeçalhos hostis montados de propósito.
- selftest: três testes novos (exec de um programa que só existe no FAT16;
  programas malformados, truncados e ausentes rejeitados; a família printf), 154
  linhas novas em `user/selftest.c`; 21 testes no total.
- `docs/quickstart.md` (124 linhas novas) e `docs/sdk.md` (103 linhas novas).

### Alterado

- O `elf_load()` (`kernel/elf.c`/`elf.h`) recebe o tamanho do arquivo e não
  confia mais na imagem: a tabela de program headers e os dados de arquivo de
  cada segmento são conferidos contra ele, os segmentos têm que ficar em
  `[0x00800000, 0x02000000)`, e todas as checagens usam aritmética de 64 bits para
  um campo de 32 bits não dar a volta. Todos os cabeçalhos são validados antes de
  qualquer coisa ser mapeada. Isso também fecha o item "`elf_load` nunca recebe o
  tamanho do arquivo / overflow de `page_end`" do plano da Fase 28. O
  `exec()`/`exec.h` repassam o tamanho.
- O heap do kernel cresce até 256 KB quando é inicializado, e o `heap_expand()`
  pega exatamente a página física em `heap_end` (`pmm_alloc_page_at()`, nova em
  `kernel/memory/pmm.c/h`) em vez da livre mais baixa; os endereços virtuais do
  heap são os físicos mapeados por identidade (veja Corrigido). O heap não pode
  mais crescer depois que existem processos, um limite registrado em
  `PROGRESS.md` para a Fase 22.
- `tools/Makefile`: os ELFs de usuário têm o alvo `user` como pré-requisito de
  ordem, então qualquer alvo que precise deles compila `user/` primeiro.
- `tools/prev/` guarda o build da v0.18.0 (a entrada "previous release" do GRUB
  desta versão).
- Documentação atualizada para esta fase: `docs/testing.md` (o selftest de 21
  testes e o `make test-elf`), `docs/filesystem.md` (o `exec()` como consumidor do
  `vfs_open()` e o risco do buffer compartilhado), `docs/syscalls.md` (resolução
  de nomes de `SYS_EXEC` / `SYS_EXEC_PIPE`), `docs/security.md` (o carregador ELF
  não confia no arquivo), `docs/shell.md` (`run` de um programa do FAT16),
  `docs/setup.md` (`make test-elf`, a regra de ordem) e o README (lista de
  arquivos, lista de documentação, `make test-elf`).
- `CLAUDE.md`: um checklist "Definition of Done" (literal, não prosa) no topo: o
  que tem que ser feito em todo commit de subtarefa (um rastro em `docs/TODO.md`,
  uma entrada `[Unreleased]` no CHANGELOG) e no commit de fechamento de uma fase
  (a entrada consolidada do CHANGELOG como item bloqueante, README, ROADMAP,
  `version.h`, TODO resolvido em documentação de verdade, PROGRESS, tabela de
  syscalls, selftest), terminando com "leia este checklist item por item contra o
  estado real dos arquivos"; mais as convenções de release: toda versão que entra
  na `main` ganha uma tag anotada `vX.Y.Z`, `make snapshot` roda na árvore da tag
  e `tools/prev/` volta em commit para a `nightly`, e um Release do GitHub com um
  zip pronto para rodar (ISO inicializável, uma imagem de disco vazia, um README
  com o comando do QEMU) é publicado; uma versão não é lançada só com a tag.
- `ROADMAP.md`: uma fase proposta "Crash handler leads into Safe Mode" é
  registrada (sem número, fora da ordem de prioridade até ganhar um lugar): um
  crash do kernel salva o dump no setor de configuração de boot, reseta sozinho e
  cai no Safe Mode com o motivo e um item "view last crash".
- Documentação separada por público: o novo `docs/quickstart.md` cobre só "baixe
  um zip de release, instale o QEMU, rode um comando" (sem toolchain, sem Docker,
  sem compilar), e o `docs/setup.md` agora é só para desenvolvedores. O `setup.md`
  foi reconferido contra o `tools/Makefile` e os scripts: agora diz que o
  Makefile roda `grub2-mkrescue` (o nome no Fedora) e que o script do Docker não
  instala nem `dosfstools` nem `python3` (os dois não verificados), documenta
  `make disk`, `make snapshot`, as flags exatas do `make run` (incluindo
  `-display
  sdl`), o menu GRUB de quatro entradas, que o argumento de boot `debug` é lido
  mas ainda não tem efeito, e ganha uma seção "Branches and versions" (`main` =
  último release com tag anotada, `nightly` = trabalho diário, o sufixo
  `-nightly`, `tools/prev/`). `README.md` e `docs/kernel.md` agora linkam o
  documento certo para cada caso.
  Continuação: os números de versão no texto explicativo do quickstart agora são
  os marcadores `vX.Y.Z` (atual) e `vA.B.C` (release anterior) em vez de valores
  fixos; a seção de instalação do QEMU cobre Linux, macOS (Homebrew, MacPorts) e
  Windows por igual; uma nova seção explica como rodar a ISO e a imagem de disco
  em outras máquinas virtuais (requisitos gerais, mais passo a passo de
  VirtualBox e VMware Workstation/Player, incluindo a conversão única de raw para
  VDI/VMDK; orientação geral, não verificada pelo projeto); e o `setup.md` agora
  explica como mudar para o branch `nightly` para compilar a versão de
  desenvolvimento.

### Corrigido

- Um page fault do kernel (`#PF` dentro de `vmm_get_user_phys_from_dir`) quando o
  heap tinha que crescer depois de existir um processo. O `heap_expand()` mapeava
  `heap_end`, um endereço dentro do intervalo de 4–8 MB mapeado por identidade,
  para a página física livre mais baixa, o que reapontava a visão do kernel da
  página física naquele endereço; se ela guardava um diretório ou tabela de
  páginas de um processo, o kernel lia o conteúdo de outra página por ali.
  Latente desde que heap e processos dividiam aquele intervalo; o primeiro
  `kmalloc` grande o bastante para crescer o heap depois do boot (um `exec()` do
  FAT16) o expôs.
- `make run` (ou qualquer alvo que precise dos programas de usuário) logo depois
  de `make
  clean` falhava com "No rule to make target ../build/user/init.elf"; agora compila
  `user/` primeiro.

<!-- entry-sha256: 00a50fed56a209d9 -->
## [0.18.0] - Fase 18: base de segurança/portabilidade (HAL, msg(ID), Safe Mode)

### Adicionado
- **Camada de abstração de hardware** (`kernel/hal.h`, `kernel/hal.c`,
  `docs/hal.md`): uma interface neutra de arquitetura sobre os drivers
  existentes, como wrappers finos que só repassam (os drivers não foram
  reescritos).
  - Console: `console_putc`, `console_puts`, `console_put_hex`,
    `console_put_dec`, `console_set_color`, `console_clear`,
    `console_set_cursor`, `console_color_t` (`CONSOLE_*`).
  - Entrada: `input_poll_key`, `input_poll_raw`, `input_flush`.
  - Dispositivo de bloco: `block_read_sector`, `block_write_sector`.
  - Energia: `power_reboot`, `power_shutdown` (acessíveis via `hal.h`).
  - Informações de boot: `hal_boot_init`, `boot_get_memory_map`,
    `boot_get_module`, `boot_get_info_region`, `boot_get_cmdline`,
    `boot_has_flag`, apoiadas em novos parsers Multiboot2 (mapa de memória, linha
    de comando) em `kernel/multiboot2.h`. O kernel ignorava a linha de comando por
    completo (a palavra `debug` da entrada "serial debug mode" do GRUB nunca era
    lida).
- **`msg(ID)`**, uma tabela central para todo texto visível ao usuário (uma
  coluna em inglês; não é um sistema de tradução): `kernel/messages.h/.c`
  (279/288 linhas novas) para o kernel (log de boot, erros, dumps, nomes de
  exceções, estados do `ps`) e `user/lib/messages.h/.c` (85/98 linhas novas) para
  o shell, o editor e o `cat` (`umsg_id_t`, `UMSG_*`, linkado só nesses
  programas). `msg()` nunca retorna NULL (`"(?)"` para um ID ruim) e funciona a
  partir do tratador de exceções. A saída não mudou. `selftest`/`forktest` e
  `init`/`spintest` não foram migrados.
- **Safe Mode** (`docs/safemode.md`), um ambiente de recuperação dentro do mesmo
  binário do kernel que roda no ring 0 antes de PMM, VMM, heap, escalonador,
  `exec` e syscalls existirem:
  - um armazenamento de configuração de boot em um setor cru (LBA 1, dentro da
    região reservada do FAT16, lido e escrito só pela E/S de bloco do HAL, linha
    mágica `# nullos-config v1`, padrões vazios quando o setor é inválido,
    protegido pelo `reserved_sectors` do setor de boot):
    `kernel/bootcfg.h/.c` (64/175 linhas novas);
  - um contador de falhas de boot (`boot_fail_count`): incrementado logo depois
    de o disco subir, zerado na primeira leitura do teclado; com
    `BOOTCFG_FAIL_THRESHOLD` (3) boots com falha seguidos, ou com `safemode` na
    linha de comando do boot, o kernel entra no Safe Mode em vez de iniciar;
  - uma interface de texto (`kernel/safemode.c`, 392 linhas novas, buffers
    estáticos, sem heap): reiniciar normalmente (zera o contador), um submenu de
    reinício, informações do disco a partir do setor de boot cru e um hexdump de
    setor; o Safe Mode só se sai reiniciando;
  - um shell restrito só de leitura (item 5 do menu, `kernel/safeshell.c`, 180
    linhas novas) que inicializa PMM, VMM, heap e FAT16 sob demanda, uma vez por
    sessão, e oferece `help`, `ls`, `cat`, `pwd`, `cd`, `back` chamando o FAT16
    direto; sem processos, sem `exec`;
  - entradas do GRUB "NullOS (Safe Mode)" (flag `safemode`) e "NullOS
    v<version> (previous release)", que inicia o kernel e o ramfs do último
    release guardados juntos em `tools/prev/`, rastreado; `make snapshot` grava o
    build atual ali (rodado à mão depois de taguear um release, nunca
    automaticamente). `tools/prev/` guarda o build da v0.17.1.

### Alterado
- Tudo fora dos drivers passa pelo HAL: `kmain`, `syscall.c`, `process.c`,
  `scheduler.c`, `exec.c`, `power.c`, `memory/{pmm,vmm,heap}.c`, `drivers/pci.c`,
  todo acesso a disco em `fs/fat16.c` e o tratador de exceções e as linhas de
  progresso do `idt.c` (o console do HAL não guarda estado próprio, então não
  adiciona risco ali). As chamadas que sobem os drivers continuam diretas. A
  checagem do magic Multiboot no `kmain` passa por `hal_boot_init()`.
- `ata_init()` roda logo depois de as interrupções serem ligadas, antes do PMM
  (continua sendo chamada uma vez), então o log de boot mostra `[ATA]` antes de
  `[PMM]`.
- `pmm_init()` consome o mapa de memória real do bootloader em vez de um bloco
  contíguo fixo: só regiões utilizáveis são liberadas (arredondadas para dentro
  até páginas, mapas fragmentados suportados), o primeiro 1 MB e de 1–4 MB
  continuam reservados, e o `kmain` marca o módulo do ramfs e o bloco de
  informações Multiboot2 como usados pelos endereços reais deles. O teto de
  alocação é um explícito 8 MB (`PMM_LIMIT_ADDR`, 2048 páginas): o kernel toca
  nas páginas físicas pelo mapa de identidade de 0–8 MB, então nada acima disso é
  entregue. É uma mitigação de um bug que já existia, registrado em `PROGRESS.md`
  (correção: Fase 22); o `[PMM] Total` no log de boot agora mostra os 8192 KB
  alocáveis (antes mostrava o antigo teto de compilação de 32768 KB).
- `tools/make_disk.sh` passa `-R 8` para o `mkfs.vfat` para o setor 1 ficar
  explicitamente fora do FAT16 (discos existentes já têm: 4 setores reservados).
- `PROGRESS.md` registra dois problemas que já existiam, achados nesta fase: o
  kernel escreve em páginas físicas pelo mapa de identidade sem conferir
  (`elf.c`, `process.c`; Fase 22), e o `edit` sem nome de arquivo não consegue
  salvar (Ctrl+S informa o enganoso "saved (no disk)").
- `kernel/version.h`: `0.18.0`, fase `18`, "Safety/portability foundation".

### Corrigido
- `pmm_free_pages()` informava a mais o total de páginas desde a Fase 2:
  `pmm_used` começava em 0 enquanto o bitmap começava todo usado, então liberar
  uma região o levava a negativo (o log de boot antigo mostrava `Free: 61440KB`
  para `Total: 32768KB`). Agora começa no total; o livre no boot é de 1024
  páginas (4096 KB), o número real.

<!-- entry-sha256: 88390aa5d6f86d15 -->
## [0.17.1] - Patch de documentação: lacunas do fechamento da v0.17.0 + reestruturação do ROADMAP

### Corrigido
- README.md/PROGRESS.md: "For planned Phases 17–31" corrigido para "17–30" (o ROADMAP foi reestruturado para terminar na Fase 30, o port do DOOM, com a v1.0.0 fechando logo depois).
- README.md: `make run` documentado como mantendo `-no-reboot`; os novos alvos `make run-reboot-test`/`make inject` da `[0.17.0]` documentados na seção "Build and run".
- docs/testing.md: o bloco de saída esperada do selftest atualizado para a saída real de 18/18 testes introduzida na `[0.17.0]` (ainda mostrava o antigo bloco de 13/13).

### Alterado
- PROGRESS.md: anotado que a entrada permanente de fallback do GRUB "NullOS vX.Y.Z (anterior)" que o CLAUDE.md exige a cada merge na `main` nunca foi de fato implementada nos merges da `v0.16.0`/`v0.17.0`, e é devida à Fase 18-B do ROADMAP.

<!-- entry-sha256: 0fb74f1393701226 -->
## [0.17.0] - Fase 17: Limpeza A (correções de auditoria, ferramentas da libnos/shell, infraestrutura de teste e build)

### Adicionado
- **Gerenciamento de energia** (`kernel/power.c/h`): `power_reboot()` pulsa o controlador 8042 (`0xFE` → porta `0x64`) depois de esvaziar o buffer de entrada dele, imprimindo uma mensagem de falha se a máquina continuar rodando depois; `power_shutdown()` acha a função de gerenciamento de energia do PIIX4 (8086:7113) via `pci_find_device()` e escreve SLP_EN/SLP_TYP=0 no registrador de E/S `PM1a_CNT` dela (ACPI S5, funciona no QEMU). `SYS_REBOOT (31)`/`SYS_SHUTDOWN (32)` e comandos de shell `reboot`/`shutdown`.
- `pci_find_device(vendor, device, &bus, &dev, &fn)` e `SYS_PCI_FIND (33)` / `nos_pci_find()`, para o `selftest` poder procurar um dispositivo específico (Intel 440FX, 8086:1237) em vez de só "achou ≥ 1"; anotado que deve quebrar quando a Fase 24 mudar o QEMU para `-machine q35`. As leituras de BAR do PCI agora dependem do tipo de cabeçalho (tipo 0: 6 BARs, bridge tipo 1: 2, CardBus tipo 2: 1).
- `fat16_get_path(cluster, out, size)` / `SYS_GETCWD (30)` / `nos_getcwd()` / `pwd` no shell: reconstrói o caminho absoluto de um diretório percorrendo as entradas `..` e procurando o nome de cada filho no pai, limitado em `FAT16_PATH_MAX_DEPTH` (16) contra uma cadeia corrompida.
- `vfs_write_all()` (substituição do arquivo inteiro, por trás do `SYS_WRITE_FILE`) agora é separado de `vfs_write()` (escrita em fluxo em `fd->pos`, por trás do `SYS_WRITE`); `fat16_write_at(parent_cluster, name, pos, ...)` faz a escrita posicional, crescendo a cadeia de clusters quando preciso, procurando o dirent de novo a cada chamada, escrevendo dados → FAT → dirent nessa ordem para uma falha de E/S não deixar um dirent afirmando mais do que foi escrito.
- Shell: `cat [file]` (`user/cat.c` estendido para imprimir um arquivo pelo nome, ou copiar o stdin quando não recebe nenhum), `cmd < file` / `cmd > file` (`run_redirected()`): o arquivo é aberto pelo shell e passado como fd pelo mesmo `SYS_EXEC_PIPE` que o operador de pipe usa (só programas externos, não combinável com `|`, builtins não podem ser redirecionados).
- `user/lib/nullos.c/h` ganha helpers de string/memória com nomes padrão (`memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp`, mais `nos_uitoa`), necessários porque o próprio GCC pode emitir chamadas a `memcpy`/`memset`/`memmove` (cópias de struct, reconhecimento de idiomas de loop); os `mem*` usam `rep movsb`/`rep stosb` para o GCC não transformar a implementação em uma chamada para si mesma. As cópias desses helpers em cada programa foram removidas.
- `tools/Makefile`: `make run-reboot-test` (igual a `make run` mas sem `-no-reboot`, para o `reboot` reiniciar de verdade o convidado em vez de parecer um desligamento); `make inject FILE=... [NAME=...]` copia um arquivo para `build/disk.img` via `mcopy` sem recompilar a ISO (só do lado do host; o `exec()` ainda não consegue carregar do FAT16, isso é a Fase 19).
- `docs/TODO.md`: um arquivo de rascunhos para a documentação devida mas ainda não escrita, a ser esvaziado no polimento de cada versão (conforme a nova convenção "Definition of Done" do CLAUDE.md).
- `user/selftest.c`: mais 6 testes (18 no total): `SYS_WRITE` acumulando além de 128 bytes através de uma fronteira de cluster, a checagem do PCI 440FX, um pipeline real de dois processos (`fork()` + cat com `SYS_EXEC_PIPE`), correção do `waitpid` com 3 filhos saindo ao mesmo tempo e `mkdir`/`cd`/`pwd` com 3 níveis de profundidade.

### Corrigido
- **`vmm_map_page()`/`vmm_map_user_page()` retornavam `void`, engolindo em silêncio um endereço fora do intervalo ou um pool de tabelas de páginas esgotado.** Agora retornam `int` (0 sucesso, `VMM_ERR_RANGE`/`VMM_ERR_NOMEM`); todo chamador (`heap_expand()`, o loop de pilha de usuário do `exec()`, `elf_load()`, `process_fork()`) confere o resultado, e os três pontos que chamam `vmm_map_user_page` agora liberam a página física que já tinham alocado em vez de vazá-la na falha.
- `vmm_map_user_page()` agora rejeita `virt < 0x800000`: os primeiros 8 MB são o mapa de identidade do kernel compartilhado pelo diretório de páginas de todo processo, então um mapeamento de usuário ali o teria alterado para todo processo.
- **A fórmula de contagem de páginas de `pmm_init(mem_upper)`, `(1024 + mem_upper) * 1024 / PAGE_SIZE`, estourava `uint32_t` para um `mem_upper` grande e dava a volta para uma contagem minúscula de páginas.** Substituída por `256 + mem_upper / 4`; liberar memória acima de 1 MB agora é pulado com um aviso se `total_pages <= 256`.
- `alloc_pid()` usava um `cli`/`sti` cru, o que religaria as interrupções cedo demais quando chamado de dentro da própria seção `cli` do `process_fork()`; trocado por `irq_save()`/`irq_restore()` (salva/restaura o EFLAGS).
- `process_spawn_user()` agora reserva o slot da tabela de processos de forma atômica (`cli`/salva EFLAGS, escolhe o slot, marca `PROCESS_BLOCKED`, atribui o pid) do mesmo jeito que o `process_fork()` já fazia, fechando a corrida documentada antes entre dois spawns simultâneos e o escalonador rodando um slot cujo `esp`/`cr3` ainda não estavam montados.
- `fat16_init()` agora rejeita um BPB com `sectors_per_cluster == 0` antes de usá-lo como divisor.
- `fat16_write_file()` recusa uma entrada de diretório e não relê mais o setor do dirent que o `dir_lookup()` acabou de deixar em `dir_buf`.
- `sys_read()` não ecoa mais um backspace em uma linha vazia, o que apagava o próprio prompt `> ` do shell.
- `SYS_READ_RAW` agora empacota um bit de Shift (bit 9) junto com o do Ctrl (bit 8), já que o kernel consome os scancodes de apertar/soltar o Shift antes de o `user/edit.c` vê-los; o `edit.c` ganha a própria tabela `sc_map_shift[]`.
- `sys_exec_pipe()` limpa a variável global `exec_arg`, já que não carrega argumento próprio; sem isso, um `arg` sobrando de um `exec()` simples anterior podia chegar ao `SYS_GETARG` do novo processo (por exemplo, um `cat` em pipe vendo um nome de arquivo velho em vez de só ler o stdin redirecionado).

### Removido
- O caminho morto de criação de tarefa de kernel, `process_spawn()`/`scheduler_spawn()` e `scheduler_task_bootstrap()` (sem uso desde que processos de usuário de verdade o substituíram), foi removido.
- `tools/run_qemu.sh`, o script antigo à parte que iniciava a ISO sem anexar o disco, foi removido em favor de `cd tools && make run`; os próximos passos impressos por `tools/setup_env.sh` foram atualizados para combinar.
- `-no-reboot` saiu do `QEMU_FLAGS` base (ficou só no novo `QEMU_FLAGS_RUN` usado por `run`/`debug`) para o `run-reboot-test` poder omiti-lo.

### Alterado
- `docs/setup.md`/`docs/kernel.md`/`docs/pipes.md`/`docs/filesystem.md`/`docs/scheduler.md`/`docs/syscalls.md`/`docs/shell.md`/`docs/testing.md`/`docs/pci.md`/`docs/memory.md` atualizados para o que está acima; `PROGRESS.md` reorganizado/condensado conforme a própria regra de manutenção de >200-300 linhas (detalhes de fases fechadas passaram a uma linha cada, apontando para CHANGELOG.md/README.md).

<!-- entry-sha256: 51454f500582513a -->
## [0.16.0] - Fase 16: pipes e waitpid de verdade

### Adicionado
- **Pipes entre processos** (`kernel/pipe.c/h`): um pool estático fixo, `pipe_table[PIPE_MAX]` (`PIPE_MAX=8`, `PIPE_BUF_SIZE=512` bytes cada), nunca alocado com `kmalloc()`, seguindo o mesmo estilo de vetor fixo de `process_table`/`g_gate_waiters` e evitando de propósito uma segunda alocação de heap não recuperada além do vazamento conhecido do `process_exit()`. Um leitor/um escritor por pipe, espelhando o precedente do `g_irq_waiter` do `ata.c`.
- `vfs_fd_t` ganha duas marcas de backend, `VFS_PIPE_READ`/`VFS_PIPE_WRITE`, e um novo `vfs_dup()` que aumenta a contagem de referências de um pipe na duplicação (`fork()`, `SYS_EXEC_PIPE`), necessário porque uma cópia crua da struct sem ele deixaria o `close()` de um dono derrubar a contagem do pipe abaixo do número de cópias ainda abertas.
- Leitura/escrita bloqueante em pipes, reusando `PROCESS_BLOCKED`/`scheduler_block_current()`: uma escrita com o buffer cheio bloqueia em `pipe->write_waiter`, uma leitura com o buffer vazio bloqueia em `pipe->read_waiter` (a menos que `write_refs == 0`, caso em que retorna EOF na hora); cada lado acorda o outro sob `cli`/`sti` quando libera espaço/produz dados. A saída do escritor propaga EOF para um leitor bloqueado; a saída do leitor propaga um erro de pipe quebrado (-1) para um escritor bloqueado.
- `SYS_PIPE (28)` / `nos_pipe(fds)`: cria um pipe, retorna um fd de leitura e um fd de escrita utilizáveis com `SYS_READ`/`SYS_WRITE` como qualquer outro fd.
- `SYS_EXEC_PIPE (29)` / `nos_exec_pipe(name, stdin_fd, stdout_fd)`: lança um estágio de pipeline sem `fork()`+`dup2()`+`exec()` (que não se aplica aqui: o `exec()` do NullOS cria um processo novo em vez de substituir a imagem do chamador, o mesmo motivo do bug de `cwd_cluster` da Fase 15). `process_spawn_user()` ganha um parâmetro `start_blocked`, repassado por `scheduler_spawn_user()`/`exec()` do mesmo jeito que o `cwd_cluster` na Fase 15: o processo novo fica `PROCESS_BLOCKED` até o `sys_exec_pipe()` preencher a `fd_table` com a(s) ponta(s) redirecionada(s) e definir `stdin_redirect`/`stdout_redirect` (novos campos de `process_t`, padrão `-1`), e então chama o novo `process_make_ready()` para mudá-lo para `PROCESS_READY`.
- `sys_read()`/`sys_write()` resolvem os fds 0/1/2 por `stdin_redirect`/`stdout_redirect` de forma transparente quando definidos, então um programa (por exemplo `user/cat.c`, um receptor mínimo de pipe que lê o stdin e escreve no stdout) não precisa saber nada de pipes.
- Shell: `cmd1 | cmd2` (`run_pipeline()` em `user/shell.c`): os dois lados têm que ser programas de verdade do ramfs, não builtins (builtins escrevem direto na VGA, nunca pelo fd 1). O shell fecha as próprias cópias dos fds de leitura/escrita do pipe depois de lançar os dois estágios (pular isso deixaria a contagem da ponta de escrita acima de 0 mesmo depois de o escritor real sair, travando o leitor para sempre) e chama `nos_wait()` nos dois pids.
- `waitpid` bloqueante de verdade: `process_t.waiting_for_pid` definido logo antes de bloquear e limpo logo depois de acordar (dentro de uma seção `cli`/`sti`, a mesma disciplina do `ata_wait_irq()`); `process_exit()` procura qualquer processo `PROCESS_BLOCKED` cujo `waiting_for_pid` bata e acorda só esses. A interface do `SYS_WAIT` (já era um pid específico, não "qualquer filho") não muda; só a implementação anterior com polling de 100 ms (`scheduler_sleep_current(10)`) é substituída.
- `docs/pipes.md`: arquivo novo com o desenho completo do pipe (armazenamento, protocolo de bloqueio, contagem de referências/EOF, `SYS_EXEC_PIPE`, teste manual).
- `user/cat.c`: um receptor mínimo de pipe, adicionado especificamente para ter uma segunda ponta de verdade para testar `forktest | cat` (builtins existentes como `ps`/`echo` ignoram o fd 1 por completo).

### Corrigido
- **`kernel/keyboard.c` não tratava o Shift de jeito nenhum**, achado porque impedia digitar `cmd1 | cmd2` no shell (`Shift+\` nunca produzia `|`, `Shift+5` nunca produzia `%`). Não havia tabela de scancodes com shift nem acompanhamento de apertar/soltar o Shift (só existia `ctrl_pressed`); todo caractere vinha da única `scancode_map` sem shift. Corrigido acompanhando o Shift (`0x2A`/`0x36` apertar, `0xAA`/`0xB6` soltar) e adicionando uma segunda tabela `scancode_map_shift`, com índices correspondentes. O caminho de scancode cru usado pela própria tabela `sc_map` do `user/edit.c` tem a mesma lacuna e foi deixado sem correção de propósito (fora de escopo; veja abaixo).
- A limpeza de fds do `sys_exit()` zerava `fd_table[slot][j].used` direto, passando por fora do `vfs_close()`; inofensivo para ramfs/FAT16 (nada além dessa flag), mas para pipes esse era o único lugar em que as referências de ponta de pipe de um processo eram liberadas na saída. O `sys_exit()` agora chama `vfs_close()` para cada fd usado.

### Alterado
- A cópia crua já existente da `fd_table` no `SYS_FORK` agora é seguida de `vfs_dup()` em cada entrada duplicada, então a referência de ponta de pipe de um filho criado por fork é contada direito (nada muda para entradas de ramfs/FAT16).
- `process_fork()` também copia os novos campos `stdin_redirect`/`stdout_redirect` do pai para o filho.

### Removido / limitações conhecidas
- A entrada por scancode cru do `user/edit.c` ainda não suporta Shift (digitar uma letra maiúscula ou um símbolo com shift dentro do editor não é afetado pela correção de teclado desta fase); registrado como dívida técnica conhecida, precisa de correção própria no caminho cru do `keyboard.c` e na tabela `sc_map` do `edit.c`.
- O `SYS_EXEC_PIPE` não tem parâmetro `arg`: os 3 registradores de syscall vão para `name`+`stdin_fd`+`stdout_fd`, então um comando em pipe não pode receber um argumento de nome de arquivo no estilo do `SYS_EXEC` nesta primeira versão.

<!-- entry-sha256: 87a2359938f551e9 -->
## [0.15.1] - libnos: biblioteca compartilhada de wrappers de syscall em espaço de usuário

### Adicionado
- `user/lib/nullos.c/h` ("libnos"): um wrapper fino `nos_*` por syscall (`nos_write`, `nos_open`, `nos_fork`, `nos_mkdir`, etc.), que faz `int $0x80` com o número `SYS_*` correspondente incluído direto de `kernel/syscall.h` e retorna o que o kernel colocou em `eax`; sem lógica extra, sem repetições. Substitui seis cópias independentes, escritas à mão, dos mesmos wrappers, antes duplicadas em `shell.c`, `edit.c`, `forktest.c`, `selftest.c`, `init.c`, `spintest.c`.
- `user/Makefile`: `lib/nullos.c` compila uma vez em `$(BUILD)/lib/nullos.o`, que a linha de link de todo programa agora inclui junto com o próprio `.c`.
- `docs/kernel.md`: nova seção "User-space syscall library (libnos)" documentando o desenho e os passos para adicionar um wrapper para uma syscall nova (uma função em `nullos.c`/`nullos.h`, sem mudanças em programas que não precisam dela).

### Alterado
- `nos_write`/`nos_read` recebem um argumento `fd` explícito. Os wrappers que eles substituíram tinham o `fd` fixo no código (`1` para escrita, `0` para leitura) em alguns programas, embora as syscalls reais `SYS_WRITE`/`SYS_READ` sempre recebessem `(fd, buf, len)`; `edit.c` e `selftest.c` já tinham chegado sozinhos à forma explícita, então isso padroniza nela.
- `nos_exec(name, arg)` substitui a antiga divisão `sys_exec(name)` / `sys_exec_arg(name, arg)` do `shell.c` pela assinatura real de 2 argumentos da syscall (`arg` pode ser `NULL`).

### Corrigido
- O antigo asm inline de um argumento do `sys_exec(name)` nunca restringia o `ecx`, então o `sys_exec` do kernel lia o lixo que estivesse em `ecx` como ponteiro do argumento. Inofensivo na prática (um endereço inválido só fazia o `copy_user_str` falhar em silêncio), mas corrigido pela forma unificada de 2 argumentos do `nos_exec` em vez de mantido.

<!-- entry-sha256: 0cb1dea06eec0fd6 -->
## [0.15.0] - Fase 15: subdiretórios no FAT16

### Adicionado
- **Subdiretórios no FAT16**: `mkdir`/`cd`, e `touch`/`edit`/`ls` que entendem caminhos (por exemplo `edit docs/notes.txt`). Um subdiretório é um dirent comum com `ATTR_DIRECTORY` cujo `first_cluster` começa uma cadeia FAT normal (cresce como dados de arquivo); o primeiro setor dele guarda as entradas `.`/`..`. A raiz continua sendo a antiga região de tamanho fixo, sem cadeia e sem `.`/`..`.
- Núcleo compartilhado de busca/inserção/percurso de caminhos em `kernel/fs/fat16.c`, substituindo a antiga varredura só da raiz, para todo caminho de código do FAT16 passar pela mesma lógica em vez de duplicá-la: `dir_iter_t`/`dir_iter_next_sector()` (percorre os setores de um diretório, raiz ou cadeia), `dir_lookup()` (o único lugar que monta o nome de 11 bytes e o compara), `dir_insert()` (o único lugar que acha um slot livre/apagado e escreve um dirent, estendendo a cadeia de um subdiretório via `fat16_alloc_cluster()` quando cheio), `resolve_path()` (percorre um caminho separado por `"/"` via `dir_lookup()`, parando logo antes do último componente), `fat16_flush_fat()`, `fat16_free_chain()`. `fat16_find`, `fat16_create`, `fat16_mkdir`, `fat16_readdir`, `fat16_resolve_dir` agora são wrappers finos sobre esse núcleo.
- `process_t.cwd_cluster` (`kernel/process.h`): o diretório atual do processo (0 = raiz). Copiado do pai para o filho em `process_fork()`. O `exec()` ganhou um parâmetro `cwd_cluster` explícito (`kernel/exec.c/.h`), repassado por `scheduler_spawn_user()`/`process_spawn_user()`, então `run`/`edit` (que criam um processo novo, não um fork do chamador) também herdam o cwd do processo que lança em vez de sempre começar na raiz.
- `SYS_CHDIR (26)` / `chdir(path)`: muda o `cwd_cluster` do chamador, só com sucesso confirmado (`fat16_resolve_dir()` retornando 1); todo caminho de falha o deixa intocado.
- `SYS_MKDIR (27)` / `mkdir(path)`: cria um diretório; idempotente se já existe um diretório com aquele nome, falha se existe um arquivo.
- A assinatura do `SYS_READDIR` mudou para aceitar um argumento de caminho opcional (NULL/vazio = cwd do chamador); um caminho dado é resolvido via `fat16_resolve_dir()` antes de qualquer coisa ser impressa, e um caminho que não resolve é informado sem cair de volta no cwd. A saída do `ls` agora marca diretórios com `<DIR>` em vez de um tamanho em bytes.
- `user/selftest.c`: quatro testes novos (`mkdir`, ida e volta de escrita/leitura de arquivo dentro de um subdiretório, `fork()` herdando `cwd_cluster`, arquivos de subdiretório não vazando para a raiz), levando a bateria a 11/11. Os nomes de arquivo dos testes foram renomeados de propósito para terem codificações FAT 8.3 distintas (`st_root.txt`/`st_sub.txt`/`st_mark.txt`) depois que uma revisão anterior com nomes `selftest_*.txt` colidiu (veja Corrigido).
- `docs/setup.md`: lista manual de pacotes do Arch Linux e uma seção de Windows/macOS documentando o caminho do `tools/docker_build.sh` (não testado em nenhuma das duas plataformas, sinalizado assim).

### Corrigido
- **`to_8_3()` descartava a extensão de qualquer nome base com mais de 8 caracteres** (por exemplo `"selftest_tmp.txt"` → `"SELFTEST"` em vez de `"SELFTEST.TXT"`): o loop do nome base parava de varrer no limite de 8 caracteres sem olhar adiante por um `.` de verdade. Agora continua varrendo (sem escrever) além do limite até achar o `.` ou o fim da string. Isso já tinha produzido uma colisão real: `selftest_tmp.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt` viravam todos o mesmo nome no disco, `SELFTESTTXT`, causando uma falha falsa na checagem de isolamento de subdiretório do `user/selftest.c` (corrigido renomeando os arquivos de teste, não mudando mais a regra de truncamento; é uma limitação inerente do 8.3).
- `to_8_3(".")`/`to_8_3("..")` agora são tratados como caso especial logo de início em vez de passar pela separação normal nome/extensão, que tratava o `.` inicial como separador de extensão e produzia bytes errados para os dois; sem isso, o `resolve_path()` nunca conseguia casar as entradas `.`/`..` que o `fat16_mkdir` escreve, quebrando `cd .`/`cd ..` em todo subdiretório.
- **`g_irq_fired` (`kernel/drivers/ata.c`) agora é zerado no momento em que um novo comando ATA é emitido** (`ata_read_sector`/`ata_write_sector`, para `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH`), não só quando uma espera por um termina. Achado por um bug intermitente durante os testes desta fase: as ~65 leituras do `fat16_init()` no boot passam pelo caminho de polling (ainda não há processo atual) e nunca consomem `g_irq_fired`, então uma IRQ de conclusão real de uma delas podia ficar obsoleta até uma espera posterior, de fato guiada por IRQ, confundi-la com a conclusão do próprio comando e retornar sem esperar.
- `run`/`edit` (`exec()`/`SYS_EXEC`) antes sempre iniciavam o processo novo na raiz, independentemente do cwd do chamador, diferente do `fork()`, que já o herdava; achado durante o teste manual desta fase.
- Um cluster de diretório recém-alocado agora é zerado explicitamente setor por setor antes de `.`/`..` serem escritos nele, para que dados sobrando de um cluster reaproveitado não possam ser lidos como dirents reais na primeira varredura.

### Alterado
- `fat16_find`/`fat16_create`/`fat16_mkdir`/`fat16_resolve_dir` agora recebem um parâmetro explícito de cluster de diretório (cwd) e resolvem caminhos relativos contra ele; `vfs_open`/`vfs_create` (`kernel/fs/vfs.c`) repassam o `cwd_cluster` do chamador. `vfs_fd_t` guarda `parent_cluster` + o último componente do caminho no momento do open/create em vez do caminho completo, então um `vfs_write()` posterior não depende do cwd do processo no momento da escrita (que pode ter mudado via `cd` desde que o arquivo foi aberto).
- `fat16_write_file(parent_cluster, name, buf, len)` agora recebe um cluster pai já resolvido e um único componente final em vez de um caminho completo.
- Política de colisão de nomes: `fat16_create` falha se já existe um diretório com aquele nome; `fat16_mkdir` falha se já existe um arquivo com aquele nome (os dois continuam idempotentes para uma entrada existente do tipo certo).
- Os números de fase 15+ do ROADMAP.md andaram um: os subdiretórios FAT16 foram planejados originalmente como "Fase 17", mas chegaram antes das duas fases ligadas a processos (pipes, fork copy-on-write) que vinham antes deles na lista, pegando o próximo número de fase concluída disponível (15); essas duas passaram a 16/17.

<!-- entry-sha256: 40385bf3e4721035 -->
## [0.14.2] - Correções da auditoria de documentação, LICENSE, convenção de push, `make debug`

### Adicionado
- `LICENSE`: arquivo de licença MIT (antes o README só dizia "MIT", sem arquivo de licença de verdade no repositório).
- `tools/Makefile`: novo alvo `make debug` usando `qemu-system-i386` (não `qemu-system-x86_64`) com `-s -S` para o GDB; o gdbstub do binário x86_64 do QEMU sempre informa o conjunto de registradores de 64 bits pelo protocolo, independentemente do `-cpu`, o que o GDB rejeita com "g packet reply is too long"; o binário i386 informa i386 simples, como esperado. O `make run` não muda e continua usando `qemu-system-x86_64`.
- `.gitignore`: artefatos de editor/IDE (`.vscode/`, `.idea/`, `*.swp`/`*.swo`, `*~`, `.DS_Store`, `Thumbs.db`).
- `CLAUDE.md`: nova seção "Regra de push" (um push para o branch de trabalho exige pelo menos um arquivo `.c`/`.h`/`.asm` alterado na tarefa; mudanças só de documentação não disparam push, a menos que corrijam retroativamente uma versão já enviada) e um fluxo refinado do CHANGELOG "`[Unreleased]`": o trabalho intermediário se acumula em `[Unreleased]` e `kernel/version.h` só sobe quando o usuário pede explicitamente para fechar uma versão, substituindo a regra anterior de subir o PATCH na hora a cada tarefa pequena.

### Corrigido
- `docs/setup.md`: corrigidas várias afirmações desatualizadas/imprecisas achadas ao auditar contra os scripts reais: o cross-compiler tem que ser `i686-elf-gcc` (32 bits), não `x86_64-elf-gcc` como o texto antigo sugeria; a seção do Docker agora descreve o `tools/docker_build.sh` real do projeto em vez de uma imagem genérica `ghcr.io/osdev/osdev-env`; as instruções do crosstool-ng miram `i686-unknown-elf` em vez de `x86_64-unknown-elf`.
- `docs/kernel.md`: a seção "Using the ramfs" descrevia `tools/mkramfs` como "a implementar" e dava passos de build manual; corrigida para refletir que `tools/make_ramfs.py` está totalmente implementado e já ligado no `make`/`make all`, e substituída pelos passos reais para adicionar um programa de usuário novo ao ramfs.
- `README.md`: a linha da licença agora linka o novo arquivo `LICENSE` em vez de só citar "MIT".

<!-- entry-sha256: d59bcdd63e1fa80c -->
## [0.14.1] - Reorganização da documentação + ferramenta de selftest

### Adicionado
- `user/selftest.c`: uma bateria automática de testes de regressão (`run selftest` no shell) cobrindo criar/escrever/ler arquivos via `SYS_CREATE`/`SYS_WRITE_FILE`/`SYS_READ`, `fork()`+`SYS_WAIT` e a contagem de dispositivos do `SYS_PCI_LIST`: uma leitura PASS/FAIL em vez de exercitar `touch`/`edit`/`ls`/`fork` à mão depois de cada mudança no kernel.
- `docs/kernel.md`, `docs/memory.md`, `docs/scheduler.md`, `docs/syscalls.md`, `docs/filesystem.md`, `docs/security.md`, `docs/pci.md`, `docs/shell.md`, `docs/testing.md`: documentação técnica por sistema separada do `README.md`, um arquivo por subsistema.
- `kernel/drivers/pci.c`/`pci.h`: `pci_device_count()` retorna a contagem do último `pci_scan_bus()` sem varrer de novo, para um chamador poder conferir "achou alguma coisa?" sem interpretar a saída de texto da VGA.

### Alterado
- `README.md` reestruturado em um índice enxuto: visão geral curta, banner de versão, uma tabela só com as fases *concluídas*, links para o `ROADMAP.md` (novo; o planejamento das fases futuras foi para lá) e para cada `docs/<subject>.md`, instruções de build, licença. A seção detalhada de planejamento das Fases 15-21, antes dentro do README, foi para o `ROADMAP.md` sem mudança de conteúdo.
- `kernel/syscall.c`: `SYS_PCI_LIST` agora retorna `pci_device_count()` em vez de sempre `0`.
- `CLAUDE.md`: documenta a nova separação README/ROADMAP/docs e o esquema de versão `MAJOR.MINOR.PATCH` (MINOR reservado só para um número de fase concluída; PATCH para trabalho intermediário (reorganização de documentação, ferramentas de teste, pequenas funções aditivas) que não mexe em MINOR/`NULLOS_PHASE`).
- Este release é, ele mesmo, um PATCH nesse novo esquema (`0.14.0` → `0.14.1`): sem fase nova, só a separação da documentação e o `selftest.c`/`pci_device_count()`.

<!-- entry-sha256: b7bb4d22c56fc748 -->
## [0.14.0] - Fase 14: endurecimento da segurança de memória do kernel

### Adicionado
- `PROGRESS.md`: novo arquivo de memória de trabalho para sessões futuras, com o estado da fase atual, decisões de arquitetura não óbvias e dívida técnica conhecida, explicitamente sem repetir o conteúdo do README.
- `kernel/version.h`: fonte única da verdade para a string de versão (`NULLOS_VERSION`/`NULLOS_PHASE`/`NULLOS_PHASE_DESC`, com `NULLOS_BANNER`/`NULLOS_SHORT_BANNER` compostos); o banner de boot em `kernel/main.c`, o `fetch`/`uname` de `user/shell.c` (incluído direto, já que são macros de texto puro sem tipos de kernel) e o `tools/grub.cfg` (gerado em tempo de build a partir de um novo `tools/grub.cfg.in`) leem dele em vez de cada um fixar a string de versão.
- `kernel/syscall.c`: `user_ptr_valid()`/`copy_from_user()`/`copy_to_user()` confirmam que todo o intervalo `[addr, addr+len)` está mapeado **e** tem `VMM_USER` (via o novo e mais rígido `vmm_get_user_phys_from_dir()`) antes de tocar em um único byte. `sys_write`, `sys_read`, `sys_write_file` e `sys_meminfo` passaram a usar essas funções, fechando 4 bugs confirmados de leitura/escrita arbitrária de memória do ring 3 → ring 0, em que um processo podia apontar uma syscall para a própria memória do kernel mapeada por identidade (heap, tabelas de páginas) para ler ou corrompê-la.
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_get_user_phys_from_dir()`, como o `vmm_get_phys_from_dir()` existente, mas também exigindo `VMM_USER` na PDE e na PTE, não só "presente" (o diretório de páginas de todo processo clona as PDE0/PDE1 do kernel, então essa região é sempre "presente" em todo lugar, mas nunca `VMM_USER`).
- `kernel/memory/heap.c`: `kmalloc()` agora rejeita logo de início qualquer `size > HEAP_MAX - HEAP_START`, antes da aritmética de "alinhar a 4 bytes" (`size + 3`), que de outra forma podia estourar em silêncio para um tamanho perto de `UINT32_MAX` e devolver um bloco muito menor que o pedido.

### Corrigido
- `kernel/syscall.c`: `user_kptr()` (o helper de resolução de byte por trás da cópia de nome de arquivo/argumento em `sys_open`/`sys_create`/`sys_exec`/`sys_getarg`) agora resolve por `vmm_get_user_phys_from_dir()` em vez do `vmm_get_phys_from_dir()` mais frouxo, fechando a mesma brecha de vazamento de memória do kernel nessas quatro syscalls sem precisar mudar nenhum ponto de chamada.
- `sys_open`: removida saída de debug que tinha sobrado.

<!-- entry-sha256: 8f9734d753e2e6cd -->
## [0.13.0] - Fase 13: fork()

### Adicionado
- `process_fork()` (`kernel/process.c`): duplicação completa (não copy-on-write) do espaço de endereçamento: um diretório de páginas novo, uma página física nova para cada página de fato mapeada no pai (código/dados/pilha) e uma entrada de tabela de fd duplicada para cada arquivo aberto. Pega um slot livre da tabela de processos de forma atômica sob `cli`/`sti` (pid atribuído e estado definido como `PROCESS_BLOCKED` em um único passo ininterruptível), então dois `fork()`s simultâneos não podem colidir no mesmo slot.
- Retomada do filho por uma pilha de kernel fabricada: o frame de 13 palavras capturado na entrada de syscall do pai (8 registradores do `pusha` + o trap frame ring3→ring0 da CPU) é copiado para a pilha do filho com `eax` forçado a 0, com o endereço de retorno apontando para um novo rótulo `isr128_resume` em `isr.asm` (logo antes do `popa`/`iret` existente) em vez da função de bootstrap normal. A primeira troca do escalonador para o filho cai em `isr128_resume`, retomando no ring 3 na instrução depois da chamada `fork()` do pai, com `eax=0`.
- `g_syscall_frame` (`kernel/syscall.c`): definido por `isr128` logo depois do `pusha`; `sys_fork()` o copia para um buffer local como primeiríssima ação (antes de qualquer coisa preemptível) para a entrada de syscall de outro processo não o sobrescrever no meio da cópia.
- `SYS_FORK` (25): `fork() → child pid (parent) / 0 (child) / -1`. Depois que `process_fork()` dá certo, duplica `fd_table[parent_slot]` em `fd_table[child_slot]` (cópia rasa; cada fd passa a acompanhar a própria posição de leitura/escrita, não a semântica de offset compartilhado do POSIX).
- `user/forktest.c`: chama `fork()` e imprime se é o pai ou o filho.
- `CLAUDE.md`: nova seção "Documentação" exigindo que o README seja atualizado como parte da mesma tarefa sempre que uma fase/recurso for concluído e o teste confirmado.

Limitações conhecidas e explicitamente fora de escopo, documentadas em comentários no código: `process_spawn()`/`process_spawn_user()` ainda pegam um slot livre sem proteção `cli`/`sti`; `process_exit()` nunca libera o `cr3` de um processo nem as páginas mapeadas dele (filhos de fork incluídos); a cópia de página supõe que as páginas físicas caem nos primeiros 8 MB mapeados por identidade, a mesma suposição que o `elf_load()` já faz.

<!-- entry-sha256: 20d49e23196a0522 -->
## [0.12.0] - Fase 12: ATA guiado por IRQ

### Alterado
- `kernel/drivers/ata.c`: `ata_read_sector`/`ata_write_sector` agora esperam a conclusão do comando pela IRQ14/15 em vez de polling em espera ocupada, sempre que chamadas de um processo escalonado; o caminho original por polling é mantido como alternativa quando não há processo atual (início do boot, por exemplo `fat16_init()` lendo o BPB antes de o escalonador rodar qualquer coisa). O `probe()` e o caminho de reset/detecção não mudam; só rodam uma vez, no boot.
- `kernel/isr.asm`/`idt.c`: novos stubs `irq14`/`irq15` (vetores 46/47) seguindo o padrão existente de IRQ0/IRQ1; `ata_init()` registra o handler e desmascara a linha do canal detectado, mais a linha de cascata IRQ2 do PIC mestre (necessária para qualquer IRQ do PIC escravo chegar à CPU).
- `ata_irq_handler()`: mínimo de propósito: confirma a IRQ do disco (ler o Status baixa a linha) e passa um processo em espera de volta para `PROCESS_READY`; nunca toca no escalonador nem faz troca de contexto por conta própria.
- `ata_wait_irq()`: verifica uma flag "a IRQ já disparou?" e, se não, marca o processo como `PROCESS_BLOCKED` e chama o novo `scheduler_block_current()`; tanto a checagem quanto a mudança de estado acontecem na mesma seção `cli`/`sti`, então uma IRQ que dispare antes de o bloqueio terminar nunca se perde.
- Novo gate de exclusão (`ata_gate_acquire`/`ata_gate_release`) serializando o acesso ao controlador ATA entre processos, já que um processo não segura mais a CPU por uma operação de disco inteira; um segundo processo esperando o gate também bloqueia de verdade (sem espera ocupada) e reconfere o estado do gate depois de ser acordado.

### Adicionado
- `PROCESS_BLOCKED` (`kernel/process.h`): um novo estado de processo, distinto de `PROCESS_SLEEPING`, para o despertar por tick do timer (`process_wake_sleepers`) nunca mexer em um processo que espera um evento externo como uma IRQ de disco.
- `scheduler_block_current()` (`kernel/scheduler.c`): um irmão do `scheduler_yield()` que sai da CPU sem forçar o estado do processo de volta para `READY`; o chamador (ou quem for dono da espera) é responsável por essa mudança. Tanto o handler de IRQ quanto o gate conferem de novo se quem espera ainda está `PROCESS_BLOCKED` antes de acordá-lo, então um processo morto enquanto esperava não consegue ressuscitar um slot da tabela de processos possivelmente reaproveitado.

<!-- entry-sha256: 56f108c3679e0540 -->
## [0.11.0] - Fase 11: enumeração do barramento PCI

### Adicionado
- `kernel/drivers/pci.c`/`pci.h`: acesso ao espaço de configuração PCI pelo Configuration Mechanism #1 legado (`outl`/`inl` de 32 bits em `CONFIG_ADDRESS`/`0xCF8` e `CONFIG_DATA`/`0xCFC`); `pci_config_read32/16/8` sempre leem o dword que contém o dado e fazem shift/máscara para as larguras menores.
- `pci_scan_bus()`: percorre barramento 0-255 × dispositivo 0-31 × função 0-7 (vendor ID `0xFFFF` = slot vazio; só testa as funções 1-7 quando o tipo de cabeçalho da função 0 se declara multifunção pelo bit `0x80`), guardando vendor/device ID, classe/subclasse/prog IF, tipo de cabeçalho e os 6 BARs crus de até 64 dispositivos em uma tabela estática.
- `pci_print_list()`: despeja essa tabela na VGA como `bus:device.function  vendor=XXXX device=XXXX class=XX/XX progif=XX htype=XX`, mais uma linha `bars:` para dispositivos com pelo menos um BAR diferente de zero.
- `SYS_PCI_LIST` (24): reimprime a tabela capturada no boot sem varrer de novo; `user/shell.c` ganha o comando `lspci`.
- `kmain` chama `pci_scan_bus()` + `pci_print_list()` logo depois do init do FAT16 (`[PCI]` no log de boot): descoberta de hardware independente, fora do caminho crítico de montagem do disco.

<!-- entry-sha256: 2b8d8c4dfb89533d -->
## [0.10.1] - Fase 10: tradução para inglês

Uma passada só de tradução de texto/comentários, sem mudança funcional. Todo arquivo fonte de kernel, userland e ferramentas com comentários, strings de boot/erro/ajuda e identificadores em português foi traduzido para inglês (`boot/boot.asm`, `docs/setup.md`, todo o `kernel/drivers/`, `kernel/fs/`, `kernel/memory/`, `kernel/{gdt,idt,isr,keyboard,main,pic,process,ramfs,scheduler,syscall,timer,usermode}.*`, `tools/{Makefile,grub.cfg,make_disk.sh,make_ramfs.py,setup_env.sh}`, `user/{edit,init,shell,spintest}.c`), tocando em 46 arquivos. O `README.md` foi reescrito inteiro em inglês (antes misturava português e inglês).

### Alterado
- `CLAUDE.md`: bem ampliado: nova seção "Debug e instrumentação temporária" (prints de debug só na serial, nunca duplicar uma chamada `serial_putchar` espelhada, remover a instrumentação temporária depois de investigar, sempre reproduzir com um disco limpo) e seção "Convenções técnicas" (C99 estrito, sem libc, sem alocação fora de `kmalloc`/`kfree`, cuidado com vetores de dirent FAT16 de tamanho fixo e comportamento indefinido, atenção a lógica de busca/comparação duplicada entre `fat16_find` e `fat16_write_file`, distinguir "a operação principal de E/S falhou" de "o flush/confirmação falhou" em funções de disco de baixo nível). Adiciona uma nova regra **"Idioma do código"**: a partir desta versão, todo código novo (comentários, mensagens de boot, strings de erro, texto de ajuda, identificadores) tem que ser escrito em inglês, e mexer em um arquivo existente é uma oportunidade de traduzir o texto em português por perto que ainda esteja no escopo; os prompts do chat continuam em português, só a saída de código/sistema passa a ser em inglês daqui em diante.

<!-- entry-sha256: 0ca34a204a15062d -->
## [0.10.0] - Fase 10: disco persistente (ATA PIO + FAT16)

### Adicionado
- `kernel/drivers/ata.c`/`ata.h`: driver ATA PIO só por polling (sem IRQ/DMA). `ata_init()` testa as quatro unidades possíveis (primário/secundário × master/slave) com `IDENTIFY` (`0xEC`) e rejeita dispositivos ATAPI pela assinatura `LBA_MID=0x14`/`LBA_HI=0xEB`; `ata_read_sector`/`ata_write_sector` fazem `READ SECTORS`(`0x20`)/`WRITE SECTORS`(`0x30`)+`CACHE FLUSH`(`0xE7`) em LBA28, fazendo polling dos bits de status `BSY`/`DRQ` (`wait_not_busy`/`wait_drq`) em vez de usar um atraso fixo.
- `kernel/fs/fat16.c`/`fat16.h`: sistema de arquivos FAT16 sobre o driver ATA. Lê o BPB do setor 0, mantém a tabela FAT inteira em cache no heap do kernel; `fat16_find`/`fat16_readdir` varrem o diretório raiz (nomes 8.3 via `to_8_3`); `fat16_read_at` segue a cadeia de clusters a partir de um offset de byte qualquer; `fat16_write_file` libera a cadeia antiga do arquivo, aloca uma nova (`fat16_alloc_cluster`), escreve os dados e grava a FAT atualizada de volta no disco (`fat16_flush_fat`); `fat16_create` acha uma entrada livre/apagada no diretório raiz e escreve um dirent vazio (idempotente: dá certo em silêncio se o arquivo já existe).
- `kernel/fs/vfs.c`/`vfs.h`: um único despachante usado pelas syscalls de arquivo: `vfs_open` tenta primeiro o ramfs (só leitura), depois o FAT16; `vfs_create` tenta `vfs_open` primeiro e só cria uma entrada FAT16 se nada foi achado; `vfs_write` se recusa a escrever em um fd do ramfs.
- Onze syscalls novas: `SYS_READ_RAW` (13, leitura bloqueante de scancode cru sem eco, `scancode | (ctrl<<8)`), `SYS_GOTOXY` (14), `SYS_CLEAR` (15), `SYS_GETARG` (16, lê a string de argumento passada pelo `SYS_EXEC` estendido), `SYS_KBD_FLUSH` (17), `SYS_SETCOLOR` (18), `SYS_SET_RAW_MODE` (19, desliga o eco do `SYS_READ`), `SYS_WAIT` (20, bloqueia até um PID sair), `SYS_READDIR` (21, lista entradas do ramfs + FAT16 na VGA), `SYS_WRITE_FILE` (22, escreve em um fd do FAT16), `SYS_CREATE` (23, abrir ou criar no FAT16).
- `kernel/keyboard.c`/`.h`: um segundo buffer circular, paralelo, de scancodes crus (`kb_raw_buf`) junto do de caracteres traduzidos, mais `keyboard_raw_nowait()` e `keyboard_flush()` (esvazia os dois buffers) por trás de `SYS_READ_RAW`/`SYS_KBD_FLUSH`.
- `user/edit.c`: um editor de texto de tela cheia: carrega um arquivo em um buffer na memória (`load_file`, criando-o via `SYS_CREATE` se não existir e mantendo o fd aberto), desenha com `SYS_GOTOXY`/`SYS_SETCOLOR`/`SYS_CLEAR`, lê teclas cruas via `SYS_READ_RAW` com `SYS_SET_RAW_MODE` ligado e salva o buffer inteiro com `SYS_WRITE_FILE` no Ctrl+S (a linha de status mostra "salvo" ou "salvo (sem disco)" se não houver disco por trás); Ctrl+Q fecha o fd e sai.
- `user/shell.c`: novos comandos `touch <name>` (cria um arquivo vazio via `SYS_CREATE`+`SYS_CLOSE`) e `ls` (lista entradas do ramfs e do FAT16 separadamente via `SYS_READDIR`); `run` agora também passa uma string de argumento pelo `SYS_EXEC`/`SYS_GETARG` estendidos.
- `tools/make_disk.sh`, `tools/Makefile` (alvo `disk`): gera um `build/disk.img` FAT16 de 32 MB via `mkfs.vfat` só se ainda não existir, então os dados no disco persistem entre rebuilds; `make run` o anexa como `-drive file=build/disk.img,format=raw,if=ide`.
- `tools/readme.txt`: arquivo modelo copiado para a imagem de disco FAT16 gerada.

### Alterado
- `kmain` agora chama `ata_init()` e `fat16_init()` logo depois de o escalonador iniciar; se não houver disco ou ele não for um FAT16 válido, o boot segue normalmente e as operações de arquivo contra o disco só retornam -1 em vez de travar.
- `SYS_WRITE` (fd 1/2) continua escrevendo só na VGA; escritas em arquivo passam pelo novo `SYS_WRITE_FILE` dedicado, que vai por `vfs_write`/`fat16_write_file`; o ramfs continua só leitura.

<!-- entry-sha256: a8abbb10570bf610 -->
## [0.9.0] - Fase 9: `SYS_OPEN`/`SYS_CLOSE`/`SYS_READ` para arquivos do ramfs

### Adicionado
- `SYS_OPEN` (11): `open(name) → fd (≥3) or -1`. Copia o nome do userland (a mesma técnica `user_kptr` do `SYS_EXEC`), procura com `ramfs_find` e aloca o primeiro slot livre em uma nova tabela de descritores de arquivo por processo.
- `SYS_CLOSE` (12): `close(fd) → 0 or -1`, libera o slot do fd.
- `kernel/syscall.c`: uma `fd_table[PROCESS_MAX][FD_PER_PROC]` global (8 descritores por processo, fds 0-2 reservados para stdin/stdout/stderr, fds de arquivo começam em 3) que acompanha `{used, offset, size, pos}` de cada arquivo do ramfs aberto, indexada por `proc_slot()` (o índice do processo na tabela de processos). `sys_exit()` agora zera todo slot de fd do processo que sai, para não vazar slots.
- `kernel/ramfs.h`: expõe `ramfs_base` (antes local ao arquivo `ramfs.c`) para o `syscall.c` ler os bytes dos arquivos direto da imagem montada.

### Alterado
- `SYS_READ` agora é polimórfico: o fd 0 continua bloqueando no teclado com eco/backspace como antes; o fd ≥ 3 lê até `len` bytes de `ramfs_base + offset + pos` para um fd aberto via `SYS_OPEN`, avança a posição sem bloquear e retorna 0 no EOF em vez de bloquear.

<!-- entry-sha256: 091a7c6e79d9c804 -->
## [0.8.0] - Fase 8: `SYS_EXEC`, Ctrl+C, PID em primeiro plano

### Adicionado
- `SYS_EXEC` (10): `exec(name) → pid or -1`. `sys_exec()` copia o nome do programa byte a byte para fora do espaço de endereçamento virtual do processo que chama via `vmm_get_phys_from_dir(cur->cr3, vaddr)` (o novo helper `user_kptr()`), depois chama o `exec()` do kernel e retorna o PID do novo processo.
- `kernel/keyboard.c`: acompanha apertar/soltar o Ctrl esquerdo (scancodes `0x1D`/`0x9D`); quando o Ctrl está segurado e `C` (`0x2E`) é apertado, injeta `0x03` no buffer circular em vez de um caractere normal.
- `kernel/syscall.c`: `sys_read()` retorna na hora com `buf[0] = 0x03` e ecoa `^C\n` quando vê esse byte, em vez de tratá-lo como uma tecla comum.
- `user/shell.c`: novo comando `run <program>` (chama `sys_exec`); o shell guarda o PID criado em `foreground_pid` e, ao receber Ctrl+C do `sys_read`, chama `sys_kill(foreground_pid)` e o limpa. `foreground_pid` é zerado sempre que um comando diferente é digitado.

<!-- entry-sha256: 6f08d285118bd613 -->
## [0.7.0] - Fase 7: `SYS_READ` + shell interativo no userland

### Adicionado
- Cinco syscalls novas: `SYS_READ` (5, `read(fd, buf, len)`: lê do buffer circular do teclado), `SYS_UPTIME` (6, ticks do PIT desde o boot), `SYS_MEMINFO` (7, `meminfo(*pmm_pages, *heap_bytes, *nprocs)`), `SYS_PS` (8, despeja a tabela de processos na VGA), `SYS_KILL` (9, `kill(pid)`).
- `kernel/keyboard.c`/`.h`: `keyboard_getchar_nowait()`, uma leitura sem bloqueio do buffer circular (retorna -1 se vazio), usada pelo loop de polling do `sys_read`.
- `kernel/syscall.c`: `sys_read(fd=0, buf, len)` faz polling de `keyboard_getchar_nowait()` com `scheduler_sleep_current(1)` entre as tentativas (para não tirar CPU de outros processos), ecoa cada caractere na VGA e trata o backspace decrementando o índice de escrita sem colocá-lo no buffer.
- `kernel/memory/heap.c`/`.h`: `heap_free_bytes()` soma os tamanhos dos blocos livres sem a saída VGA do `heap_dump()`, para o `SYS_MEMINFO` consumir.
- `user/shell.c`: o primeiro shell interativo. Lê uma linha via `SYS_READ` e despacha para `help`, `uname`, `fetch` (banner ASCII com SO/arquitetura/uptime/PMM livre/heap livre/contagem de processos), `ps`, `mem`, `echo <text>`, `kill <pid>`, `clear`, `exit`. Com `sh_strlen`/`sh_strcmp`/`sh_strncmp`/`sh_uitoa` próprios, feitos à mão (sem libc).
- `tools/Makefile`, `user/Makefile`: compilam e empacotam o `shell.elf`.

### Alterado
- `kernel/keyboard.c`: o handler da IRQ1 não ecoa mais os caracteres direto na VGA (`vga_putchar(c)` removido do `keyboard_callback`); o eco agora é responsabilidade do `sys_read`, já que um eco cego no nível do hardware se somaria ao do nível de syscall.
- `kernel/process.c`: `process_exit()` agora volta o processo para `PROCESS_UNUSED` (liberando o slot da tabela para reuso) em vez de `PROCESS_ZOMBIE`, que o escalonador nunca recuperava.
- `kernel/main.c`: as tarefas de debug de kernel em segundo plano `heartbeat_task`/`heap_watch_task` da Fase 3 foram removidas, e o `kmain` agora faz `exec()` do `shell` em vez de `init`/`spintest`; o shell é dono exclusivo de VGA/teclado no boot.
- `user/init.c`: simplificado para `SYS_WRITE` + `SYS_EXIT` (antes ficava em loop eterno chamando `SYS_YIELD`).

<!-- entry-sha256: 526359e0cf1ca11a -->
## [0.6.0] - Fase 6: valores de retorno de syscall + preempção pela IRQ0

### Adicionado
- `kernel/timer.c`: o handler da IRQ0 do PIT agora impõe uma fatia de tempo de preempção: depois de `scheduler_tick()`, se o processo que está rodando segurou a CPU por `PREEMPT_TICKS` (10 ticks = 100 ms a 100 Hz), ele chama `scheduler_yield()` em nome dele, então um processo que nunca chama `yield`/`sleep` não monopoliza mais a CPU.
- `user/spintest.c`: um novo programa de teste no userland com um loop ocupado apertado que nunca cede (imprime "spintest: still spinning" a cada 5 milhões de iterações), adicionado especificamente para exercitar o novo caminho de preempção.
- `kmain` agora faz `exec()` de `init` e `spintest` quando há um módulo de ramfs.
- `tools/Makefile`, `user/Makefile`: compilam e empacotam `spintest.elf` na imagem do ramfs junto do `init.elf`.

### Corrigido
- `kernel/isr.asm`: `isr128` agora escreve o valor de retorno da syscall no slot `eax` salvo do frame do `pusha` antes do `popa`, então um programa ring 3 de fato recebe o resultado da syscall em `eax` depois de `int 0x80`; isso tinha sido implementado uma vez na v0.4.0 e depois revertido na v0.5.0.
- `user/init.c`: os blocos inline `int $0x80` de `sys_write`/`sys_yield` ganharam restrições de saída/entrada `"=a"`/`"0"` para o GCC não supor que o `eax` não muda através da syscall (sem isso, o `-O2` podia reaproveitar um valor velho de `eax` na próxima syscall em vez de recarregar o número da syscall).

<!-- entry-sha256: 851c48f080720cc6 -->
## [0.5.0] - Fase 5: ramfs + carregador ELF32 + `exec()`

### Adicionado
- `kernel/multiboot2.h`: parser mínimo das informações Multiboot2 (`multiboot2_find_module()`) que percorre a lista de tags alinhadas em 8 bytes da MBI procurando uma tag do tipo 3 (módulo) e retorna o endereço físico inicial/final do módulo, se o GRUB carregou um.
- `kernel/ramfs.c`/`ramfs.h`: ramfs plano só de leitura sobre um módulo do GRUB: `ramfs_init(data, size)` lê uma contagem de entradas `uint32_t` seguida de um vetor de `ramfs_entry_t` (nome de 32 bytes + offset + tamanho), e `ramfs_find(name)` faz uma varredura linear com um `strcmp` feito à mão (sem libc).
- `kernel/elf.c`/`elf.h`: carregador ELF32 mínimo (`elf_load(cr3, elf_data, &entry_point)`). Valida o magic do ELF, a classe (32 bits), a endianness (little-endian), o tipo (`ET_EXEC`) e a máquina (`EM_386`); percorre os program headers `PT_LOAD`, aloca e zera uma página física para cada página coberta por `[vaddr, vaddr+memsz)`, as mapeia no diretório de páginas do processo alvo via `vmm_map_user_page` e copia `p_filesz` bytes de dados do arquivo para as páginas mapeadas (resolvendo cada destino pelo novo `vmm_get_phys_from_dir()`, já que o CR3 alvo ainda não está ativo).
- `kernel/exec.c`/`exec.h`: `exec(name)` junta a busca no ramfs, a carga do ELF e a criação do processo: acha o arquivo no ramfs, cria um diretório de páginas novo, carrega o ELF nele, mapeia uma pilha de usuário de 8 KB (`USER_STACK_PAGES` = 2) em `0x02000000` e o cria com `scheduler_spawn_user`.
- `tools/make_ramfs.py`: monta a imagem do ramfs (cabeçalho `num_entries` + tabela de entradas de tamanho fixo + dados dos arquivos concatenados) a partir de argumentos `name=path` na linha de comando.
- `user/Makefile`, `user/link.ld`, `user/init.c`: o primeiro programa de userland. Linkado estaticamente em `0x01000000` com `-nostdlib`, ele chama `SYS_WRITE`/`SYS_YIELD` direto via `int $0x80` inline e imprime `"init: hello from userland!\n"` em um loop de `sys_yield()`.
- `tools/Makefile`: novo alvo `user` compila `user/init.c` via `user/Makefile`; uma regra `$(RAMFS_IMG)` roda `make_ramfs.py` sobre o `init.elf` compilado, e a regra da ISO agora copia `ramfs.img` junto do kernel e o registra com `module2` em `tools/grub.cfg` (nas entradas do GRUB padrão e de debug serial).

### Alterado
- `kernel/main.c`: o blob de teste ring 3 embutido das Fases 3b/4 (`user_blob`, `spawn_user_test`) e o helper sem uso `test_heap()` foram removidos; o `kmain` agora procura um módulo do GRUB e, se houver, chama `ramfs_init()` nele e `exec("init")`. A falta de um módulo não é fatal: o kernel registra e continua sem processo de usuário.
- `kernel/isr.asm`: `isr128` não escreve mais o valor de retorno da syscall no slot `eax` salvo antes do `popa`; um programa ring 3 agora recebe de volta o próprio `eax` original depois de `int 0x80`, não o resultado da syscall. (O valor de retorno de `SYS_GETPID`, por exemplo, não é mais observável no userland depois desta mudança; nenhum chamador depende dele hoje.)

<!-- entry-sha256: 0ac8f8c29783e14b -->
## [0.4.0] - Fase 3b + Fase 4: troca de contexto, tratadores de exceção, modo usuário ring 3, syscalls

O próprio banner de versão do projeto ficou em `v0.4.0` nas duas fases desta entrada: a Fase 4 saiu sem o próprio aumento de versão (o diff abaixo está combinado em vez de dividido em uma versão intermediária inventada que o projeto nunca usou de fato).

### Adicionado
- `CLAUDE.md`: primeira versão das regras de verificação do projeto (nunca iniciar o QEMU automaticamente, sem sleeps longos, sempre informar o comando exato para o usuário rodar à mão).
- `kernel/tss.c`/`tss.h`: Task State Segment (`tss_entry_t`, o layout completo de 26 campos do TSS x86): `tss_init()` o zera e define `ss0`/`esp0` (a pilha ring 0 que a CPU carrega em uma transição ring 3 → ring 0) mais os valores de segmento ring 3; `tss_set_stack()` atualiza `ss0`/`esp0` por processo antes de cada troca de contexto; uma nova entrada da GDT (`GDT_TSS`, seletor `0x28`) é carregada com `ltr` em `gdt_init()`.
- `kernel/usermode.asm`/`usermode.h`: `jump_to_usermode(entry, user_esp)` monta o frame de `iret` de 5 palavras (`ss`, `esp`, `eflags` com `IF` forçado, `cs`, `eip`) apontando para os seletores ring 3 (`CS=0x1B`, `SS/DS/ES/FS/GS=0x23`) e executa `iret` para descer ao ring 3. Não retorna.
- `kernel/syscall.c`/`syscall.h`: despachante de syscalls (`syscall_handler(num, arg1, arg2, arg3)`) com quatro syscalls: `SYS_WRITE` (escreve só na VGA, ainda sem tabela de fd de verdade), `SYS_EXIT` (sai e cede, nunca retorna), `SYS_YIELD`, `SYS_GETPID`. Números de syscall desconhecidos imprimem um aviso e retornam `-1`.
- `kernel/idt.c`/`kernel/isr.asm`: IDT completa de 256 entradas (antes 48), tratamento de exceções da CPU para os vetores 0-31 via um par de macros NASM `ISR_NOERRCODE`/`ISR_ERRCODE` que gera `isr0`-`isr31`, um stub compartilhado `isr_exc_common` que chama o novo `exception_handler(int_no, err_code, eip)` em C, que imprime o nome da exceção (uma tabela de 32 nomes), EIP, código de erro e (para `#PF`) `CR2` mais as flags decodificadas do page fault (proteção/escrita/usuário) antes de parar. O gate de syscall (`isr128`, vetor `0x80`) é instalado com DPL=3 para o ring 3 poder chamá-lo direto via `int 0x80`; ele copia `eax`/`ebx`/`ecx`/`edx` para argumentos cdecl do `syscall_handler` e restaura os registradores com `popa` antes do `iret`.
- `kernel/serial.c`/`serial.h`: driver da COM1 (`0x3F8`) (`serial_init`, `serial_putchar`) espelhando toda a saída da VGA na porta serial para captura com `-serial stdio`; `vga_putchar()` agora também chama `serial_putchar()` para todo caractere (incluindo o `\r` automático no `\n`).
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_create_directory()` aloca um diretório de páginas novo (tem que estar nos primeiros 8 MB), clona nele as duas entradas de tabela de páginas do kernel (mapa de identidade de 0-8 MB) e deixa o resto zerado; `vmm_map_user_page(pd_phys, virt, phys)` mapeia uma página com flags de usuário+escrita em um diretório qualquer (não ativo), percorrendo-o pelo endereço físico mapeado por identidade; `vmm_get_kernel_directory()`, `vmm_switch_directory()`.
- `kernel/process.c`/`process.h`: adiciona os campos `cr3`, `user_stack`, `user_esp`; `process_spawn()` agora cria um diretório de páginas privado por processo (voltando ao do kernel se a criação falhar); o novo `process_spawn_user()` monta um processo cujo campo `arg` guarda o EIP de entrada ring 3 e `user_esp` guarda o ponteiro de pilha ring 3.
- `kernel/scheduler.c`/`scheduler.h`: `scheduler_spawn_user()` envolve `process_spawn_user` com um trampolim `user_task_bootstrap` que atualiza o TSS (`tss_set_stack`) e chama `jump_to_usermode`. `scheduler_run_once()` agora também chama `tss_set_stack()` antes de trocar para qualquer processo (kernel ou usuário), para um `int 0x80`/exceção posterior voltar para a pilha de kernel certa.
- `kernel/context_switch.asm`: `context_switch()` ganhou um terceiro argumento, `new_cr3`: se for diferente de zero, é carregado no `CR3` entre salvar a pilha antiga e mudar para a nova, dando a cada processo o próprio espaço de endereçamento através de uma troca de contexto.
- `kernel/main.c`: adiciona um programa de teste ring 3 embutido (`user_blob`, código de máquina x86 cru fazendo `SYS_WRITE`, `SYS_GETPID` e depois um loop de `SYS_YIELD`) e `spawn_user_test()`, que cria um diretório de páginas isolado, mapeia as páginas de código e pilha do blob e o cria via `scheduler_spawn_user`.
- `tools/Makefile`: adiciona `kernel/{serial,syscall,tss}.c` e `kernel/usermode.asm`; troca `grub-mkrescue` por `grub2-mkrescue`.

O caminho de retorno de `isr128` também escreve o resultado do `syscall_handler` no slot `eax` do frame salvo do `pusha` antes do `popa`, então o ring 3 recebe o valor de retorno da syscall em `eax` depois de `int 0x80` (isso foi desfeito na v0.5.0; veja aquela entrada).

<!-- entry-sha256: 6e16088de8d9fef6 -->
## [0.3.0] - Fase 3a: escalonador cooperativo

### Adicionado
- `kernel/process.c`/`process.h`: tabela de processos de tamanho fixo (`PROCESS_MAX` = 16), cada um com a própria pilha de kernel de 4 KB (`process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE]`). `process_spawn()` monta um frame de pilha inicial via `build_initial_stack()` (empurra o ponto de entrada do bootstrap mais quatro slots callee-saved zerados para os `pop`s do `context_switch` caírem certo na primeira execução) e atribui um nome (`copy_name`, padrão `"kernel-task"`), um PID sempre crescente e o estado `PROCESS_READY`. Estados: `UNUSED`/`READY`/`RUNNING`/`SLEEPING`/`ZOMBIE`. `process_sleep`/`process_wake_sleepers` (por ticks), `process_exit` (marca `ZOMBIE`, ainda sem recuperação), `process_dump()` para uma tabela PID/estado/execuções/ESP/nome.
- `kernel/scheduler.c`/`scheduler.h`: escalonador cooperativo round-robin em cima do `process.c`. `scheduler_spawn()` envolve `process_spawn` com um trampolim `scheduler_task_bootstrap` que chama o ponto de entrada da tarefa e depois faz `process_exit` e `scheduler_yield()` quando ele retorna. `scheduler_run_once()` varre a tabela de processos a partir do índice que rodou por último e troca para o primeiro `READY` achado; `scheduler_yield()`/`scheduler_sleep_current(ticks)` deixam uma tarefa em execução ceder a CPU por vontade própria. `scheduler_tick()` (chamado pela IRQ do PIT) acorda processos dormindo cujo prazo passou.
- `kernel/context_switch.asm`: `context_switch(uint32_t *old_esp, uint32_t new_esp)`: salva `ebp`/`ebx`/`esi`/`edi` na pilha atual, guarda `esp` em `*old_esp`, muda `esp` para `new_esp` e restaura os quatro registradores antes de retornar (agora na pilha nova).
- `kernel/timer.c`: o callback da IRQ0 do PIT agora também chama `scheduler_tick(ticks)` a cada tick.
- `kernel/main.c`: cria duas tarefas de kernel via `scheduler_spawn`, `heartbeat_task` (imprime um contador de batidas a cada 100 ticks) e `heap_watch_task` (despeja o heap a cada 250 ticks), e o loop principal agora chama `scheduler_run_once()` antes de cada `hlt` em vez de só parar.
- `tools/docker_build.sh`, `tools/run_qemu.sh`: novos scripts auxiliares envolvendo a imagem Docker de cross-compile (`randomdude/gcc-cross-i686-elf`) e a chamada do QEMU, substituindo as instruções manuais de `tools/setup_env.sh`.
- `tools/Makefile`: cross-compiler trocado de `x86_64-elf-gcc`/`-ld` para `i686-elf-gcc`/`-ld`; adiciona `kernel/context_switch.asm` a `ASM_SRCS` e `kernel/{process,scheduler}.c` a `C_SRCS`.

### Corrigido
- `kernel/memory/heap.c`: o caminho de expansão do heap do `kmalloc()` agora anexa a região recém-crescida à lista de blocos livres existente (andando até o fim e juntando com ele se estiver livre) em vez de sobrescrever `heap_start_ptr` com um bloco que cobre só a última página; o comportamento da v0.2.0 na prática vazava toda página alocada antes da primeira expansão.
- `kernel/memory/pmm.c`: a região marcada como usada para a imagem do kernel em `pmm_init()` cresceu de `0x10000` (64 KB) para `0x300000` (3 MB) bytes a partir de `0x100000`, agora que as pilhas de processo e outras estruturas colocadas estaticamente precisam de mais memória baixa reservada.
- `boot/boot.asm`: `MB2_CHECKSUM` agora é calculado como `0x100000000 - (...)` em vez de uma negação pura, evitando depender do tratamento do NASM para um imediato negativo em um campo de 32 bits sem sinal.
- `boot/linker.ld`: a seção `.multiboot2` ganha `ALIGN(8)` e o cabeçalho é envolvido em `KEEP(...)` para o linker não descartá-lo como não referenciado.

<!-- entry-sha256: ee60a2fcf36cef4d -->
## [0.2.0] - Fase 2: PMM, VMM, heap do kernel

### Adicionado
- `kernel/memory/pmm.c`/`pmm.h`: Physical Memory Manager baseado em bitmap. Bitmap fixo em `0x202000` (logo depois da IDT), acompanha até 8192 páginas (32 MB); `pmm_init(mem_upper)` marca tudo como usado por padrão, libera a memória alta acima de 1 MB e depois marca de novo como usados a imagem do kernel (`0x100000`, 64 KB), a região da IDT (`0x200000`, 12 KB) e a memória baixa (`0x0F0000`, 64 KB). `pmm_alloc_page`/`pmm_free_page`/`pmm_mark_used`/`pmm_mark_free`/`pmm_free_pages`/`pmm_total_pages`/`pmm_dump`.
- `kernel/memory/vmm.c`/`vmm.h`: Virtual Memory Manager com um diretório de páginas no endereço físico fixo `0x10A000` e tabelas de páginas a partir de `0x10B000`. `vmm_init()` mapeia por identidade os primeiros 8 MB (duas tabelas de páginas, `pt0`/`pt1`) e liga a paginação definindo `CR3` e o bit `CR0.PG`. `vmm_map_page`/`vmm_unmap_page`/`vmm_get_phys`/`vmm_dump`; tabelas de páginas para entradas de diretório ainda não mapeadas são alocadas sob demanda de um ponteiro que só avança (`pt_next`) dentro do intervalo reservado `PAGE_TABLE_START`-`PAGE_TABLE_END`.
- `kernel/memory/heap.c`/`heap.h`: heap do kernel (`kmalloc`/`kfree`) começando em `0x400000` (4 MB), crescendo até `0x800000` (8 MB) via `heap_expand()`, que aloca páginas físicas do PMM e as mapeia pelo VMM. Os blocos são uma lista duplamente encadeada de `block_header_t` (magic `MAGIC_FREE`/`MAGIC_USED`, tamanho, próximo/anterior), alocação first-fit com divisão de blocos, junção de blocos livres vizinhos no `kfree` e `heap_dump()` para as contagens de bytes livres/usados. (Um problema conhecido nesta altura: crescer o heap quando nenhum bloco livre serve recria um único bloco cobrindo só a página recém-adicionada, em vez de anexá-la à lista livre existente; corrigido na v0.3.0.)
- `kernel/main.c`: adiciona um helper `test_heap()` exercitando `kmalloc`/`kfree`/`heap_dump` (aloca blocos de 64/128/256 bytes, libera o do meio, realoca, libera o resto), liga o init de PMM → VMM → heap na sequência de boot com `OK`/saída de dump para cada um e atualiza o banner de status da Fase 2. O próprio `test_heap()` não é chamado no caminho normal de boot neste commit.
- `tools/Makefile`: adiciona `kernel/memory/{pmm,vmm,heap}.c` a `C_SRCS` e cria `build/kernel/memory/` em `dirs`.

<!-- entry-sha256: 8a68b95f099faf9f -->
## [0.1.0] - Fase 1: GDT, IDT, PIC, PIT, teclado PS/2

### Adicionado
- `kernel/gdt.c`/`gdt.h`: GDT de 5 entradas (nula, código de kernel, dados de kernel, código de usuário, dados de usuário; as entradas ring 3 estão definidas mas ainda não usadas por nenhum caminho de código) montada com `gdt_set_entry()` e carregada pelo novo `kernel/gdt_flush.asm` (`lgdt` + recarga dos registradores de segmento + far jump para recarregar o `CS`).
- `kernel/idt.c`/`idt.h`, `kernel/isr.asm`: IDT de 48 entradas colocada no endereço físico fixo `0x200000`, `idt_flush` (`lidt`), um `isr_handler()` genérico que imprime `*** EXCEPTION N ***` e para, uma tabela de despacho `irq_handler()` (`idt_register_handler`) que envia o EOI do PIC (`0x20`, mais `0xA0` para o escravo) antes de chamar o callback registrado, e stubs `irq0`/`irq1` escritos à mão em assembly (`pusha`/`call irq_handler`/`popa`/`iret`).
- `kernel/pic.c`/`pic.h`: driver do PIC 8259: `pic_init()` remapeia IRQ0-7 para os vetores de interrupção 32-39 e IRQ8-15 para 40-47 (sequência ICW1-ICW4 com atrasos de `io_wait()`), mais `pic_mask_irq`/`pic_unmask_irq`.
- `kernel/timer.c`/`timer.h`: driver do PIT em uma frequência configurável (100 Hz a partir do `kmain`) usando o canal 0 (`0x40`)/porta de comando (`0x43`), registrado como handler da IRQ0; `timer_get_ticks()` e um `timer_sleep(ms)` de `hlt` ocupado.
- `kernel/keyboard.c`/`keyboard.h`: driver de teclado PS/2: uma tabela de scancodes de 128 entradas no layout US, um buffer circular de 256 bytes alimentado pelo handler da IRQ1 (`keyboard_callback`, porta `0x60`), `keyboard_getchar()` (bloqueia em `hlt` até haver uma tecla no buffer) e `keyboard_haschar()`. Todo caractere recebido também é ecoado direto em `vga_putchar`.
- `kernel/main.c`: o `kmain` agora roda GDT → PIC (as 16 IRQs mascaradas no começo) → IDT → PIT (100 Hz) → init do teclado, depois `sti`, e imprime uma linha de status `OK`/`FALHOU` por etapa (`print_tag`/`print_ok`) em vez da saída da Fase 0.
- `tools/Makefile`: `CFLAGS`/`ASM_SRCS`/`C_SRCS` estendidos para os cinco arquivos novos; o alvo `debug`/GDB e a flag `-nostdinc` da Fase 0 foram retirados nesta passada.

### Corrigido
- Nada: esta é a primeira fase depois do esqueleto de boot inicial, então ainda não há contra o que regredir.

Nota: um backup de editor perdido, `kernel/main.c.save` (uma duplicata acidental de `main.c` do meio de uma sessão, com alguns erros de digitação em `#include`, por exemplo `#include "timer.c"` em vez de `timer.h`), foi para commit junto desta fase e ficou na árvore até ser removido na v0.20.1.

<!-- entry-sha256: 3a47bd382c94f48d -->
## [0.0.1] - Fase 0: boot + driver VGA

Commit inicial. Estado da árvore nesta tag:

### Adicionado
- `boot/boot.asm`: cabeçalho Multiboot2 (`mb2_header`, magic `0xE85250D6`, tag de arquitetura i386, checksum calculado como soma negativa, uma tag final obrigatória) e `_start`, que desliga as interrupções, monta uma pilha de 16 KB em `.bss` (`stack_bottom`/`stack_top`), empurra o magic Multiboot e o ponteiro de informações que o GRUB deixa em `eax`/`ebx` e chama `kmain`.
- `boot/linker.ld`: linka o kernel em `0x100000` (1 MB, onde o GRUB o carrega), com as seções `.multiboot2`, `.text`, `.rodata`, `.data`, `.bss` nessa ordem e `.comment`/`.note*`/`.eh_frame*` descartadas.
- `kernel/drivers/vga.c`/`vga.h`: driver VGA de modo texto 80x25 escrevendo direto em `0xB8000`. `vga_init`/`vga_clear`/`vga_set_color`/`vga_set_cursor`/`vga_putchar`/`vga_puts`/`vga_puthex`/`vga_putdec`; `vga_putchar` trata `\n`/`\r`/`\t`/`\b`, rola o buffer uma linha para cima via `vga_scroll` depois da linha 25 e move o cursor de hardware pelas portas de E/S `0x3D4`/`0x3D5`.
- `kernel/main.c`: `kmain(multiboot_magic, multiboot_info_addr)` inicializa a VGA, imprime um banner ASCII "NullOS" e uma linha de status "Fase 0", valida o magic Multiboot2 (`0x36d76289`) e para com uma mensagem de erro se não bater, imprime o endereço de carga do kernel e confirma que a VGA está ativa, e então fica em um loop `cli`/`hlt` (ainda sem escalonador).
- `tools/Makefile`: faz cross-compile com `x86_64-elf-gcc`/`x86_64-elf-ld`/`nasm` (`-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -nostdinc -O2 -Wall -Wextra`), linka com o `linker.ld` próprio e empacota uma ISO inicializável via `grub-mkrescue`. Alvos: `all`, `run` (QEMU com serial stdio, sem reboot/shutdown), `debug` (QEMU + GDB anexado em `kmain`), `clean`.
- `tools/grub.cfg`, `tools/setup_env.sh`: entrada de menu do GRUB e um script auxiliar documentando opções de setup do cross-compiler.
- `docs/setup.md`: notas de setup de build/toolchain.
- `README.md`: apresentação do projeto ("um sistema operacional experimental construído inteiramente com ajuda de IA"), tabela do roadmap de fases (0 concluída, 1–9 planejadas) e um diagrama de arquitetura em texto (`User Applications` / `Core Apps + GUI` / `libnull` / `System Services` / `NullKernel` / `Hardware`).

Todos os comentários no código, mensagens de boot e o README estavam em português/misto português-inglês nesta altura (a regra de só inglês só foi introduzida na v0.10.1).
