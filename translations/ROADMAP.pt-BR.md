<!-- translation-source-sha256: e5855369b2fec445 -->
# Roadmap

O que está planejado. O que já saiu está no [CHANGELOG.md](../CHANGELOG.md), e como cada sistema funciona está em [docs/](../docs/README.md).

## v1.0.0

A `v1.0.0-rc.6` traz a candidata a ABI 1.0 ([docs/abi-review-1.0.md](../docs/abi-review-1.0.md)) e o DOOM pronto pra rodar.

- O dono testa a versão candidata num PC de verdade, com o DOOM incluído. Se aparecer um problema, a correção sai como `v1.0.0-rc.7` e assim por diante; enquanto as candidatas estão em teste, a ABI ainda pode mudar.
- A `v1.0.0` só ganha a tag depois que o dono testar e disser que pode. Dali em diante, uma mudança segue a Fase 29: um número novo, a chamada antiga mantida e marcada como `obsolete`, e os programas `compat` guardados (`tools/compat/1.0/`) são a suíte em que todo kernel 1.x precisa passar no CI.

## Não bloqueia a versão

- Safe Mode: uma ação de apagar e uma checagem de disco com "só verificar" e "verificar e reparar".
- VirtualBox na suíte de testes, quando houver uma máquina de testes com virtualização por hardware.
- Seguir o [docs/setup.md](../docs/setup.md) do começo ao fim no Windows.

Não tem gerenciador de pacotes neste roadmap: a ideia foi avaliada e descartada.

## Depois da 1.0: Anode, o SDK em repositório próprio

Anode é o nome do SDK do BooleOS, escolhido pelo dono em 2026-12-12. Até a 1.0 ele fica neste repositório (`sdk/`, a libnos em `user/lib/`, `docs/sdk.md`), porque a ABI muda a cada versão e um repositório separado exigiria duas releases casadas toda vez. Quando a Fase 35 congelar a ABI, o Anode vai pro repositório dele como um pacote pronto pra baixar: o cross-compiler, os headers e a biblioteca da libnos, e o Balun pra rodar os programas no próprio sistema de quem desenvolve.

## Depois da 1.0: janelas

Saiu da Fase 28, que entrega um lançador em tela cheia (Raster) e a tecla Super. Um sistema de janelas é API nova em cima da ABI congelada, então é trabalho de MINOR, não um MAJOR novo.

- Janelas: vários programas na tela ao mesmo tempo, cada um desenhando no próprio retângulo; o Cathode compõe todos.
- **Alt+Tab** troca entre os programas abertos (o teclado vai pro que está na frente e os outros esperam, como o Raster da tecla Super já faz com o programa que está embaixo).
- A tecla Super continua abrindo e fechando o Raster por cima das janelas.

## Depois da 1.0: outras arquiteturas

Um plano curto, sem compromisso com datas. A ordem importa mais que a lista.

- **1.0 = a ABI congelada**, com compatibilidade pra programas antigos: um programa compilado pra 1.0 continua rodando em todas as versões 1.x (a Fase 29 define as regras, incluindo uma ABI que não depende da arquitetura).
- **Os ports vêm depois disso:** x86-64, ARM, LoongArch e RISC-V, cada um como um diretório novo ao lado de `arch/x86` (Fase 27), atrás das mesmas interfaces. Um port é trabalho de MINOR (só acrescenta), não um MAJOR novo, desde que a ABI de syscalls não mude.
- **Perto do fim da 0.x, um x86-64 mínimo que só dá boot no QEMU** (long mode, paginação, saída serial, a HAL respondendo) pra provar que a separação da Fase 27 e a ABI independente de arquitetura da Fase 29 se sustentam antes que a 1.0 congele as duas. É um teste do design, não um port com suporte.
- **Um formato de programa portátil, no espírito do WebAssembly.** Um binário só que roda em todas as arquiteturas, compilado ou interpretado pelo sistema na primeira execução, pra um programa não precisar de uma build por arquitetura. A pesquisa fica pra depois da 1.0; até lá, o pacote multiarquitetura da Fase 29 cobre essa falta.
- **Um tradutor de x86-32 pros outros ports**, pra que programas compilados pra 1.x em x86 de 32 bits continuem rodando em x86-64, ARM, LoongArch e RISC-V (como o Rosetta ou o FEX). O x86-64 pode primeiro rodar esses programas nativamente num modo de compatibilidade; o tradutor é pros demais.
- **O sistema x86 de 32 bits vira uma LTS congelada** (só correções de segurança e de bugs) na versão 1.x em que os outros ports ficarem prontos.
