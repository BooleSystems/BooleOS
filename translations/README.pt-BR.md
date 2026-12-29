<!-- translation-source-sha256: 82af32479cc5ada1 -->
# BooleOS

[English](../README.md) | **Português** | [Español](README.es.md) | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | [Français](README.fr.md)

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v1.0.0-rc.8 - Phase 35: ABI 1.0 release candidate
```

O BooleOS é um sistema operacional pequeno pra PCs, escrito do zero. Ele tem kernel próprio, então não tem Linux nem BSD por baixo. Você liga, aparece um lançador, e dali dá pra abrir um shell, um editor de texto e o DOOM.

É um projeto de hobby. Todo o código é escrito por IA (Claude), sob a direção do dono do projeto.

## O que dá pra fazer com ele

**Abrir programas.** Ele liga no **Raster**, um lançador gráfico que você controla pelo teclado ou pelo mouse. A tecla Super (Windows) traz o Raster de volta por cima do que estiver rodando, e o programa que estava ali espera no ponto em que parou. Se você prefere digitar, saia do Raster e você cai no shell.

**Mexer com arquivos.** O shell lista e entra em pastas, copia, move e apaga arquivos, junta programas com pipes, redireciona a entrada e a saída deles e aceita vários comandos numa linha só. O `edit` é um editor de texto pequeno. Os arquivos ficam num disco de verdade (FAT16 ou FAT32), então continuam lá depois de reiniciar.

**Jogar DOOM.** Digite `run doom` ou escolha DOOM no Raster: o BooleOS vem com a primeira fase do Freedoom (censurada). Pra ter o jogo inteiro, coloque o seu `doom1.wad` ou o Freedoom no disco. Salvar e carregar funcionam. O jogo não tem som nem mouse.

**Ver o que tem na máquina.** O `ps` mostra o que está rodando, o `mem` quanta memória está livre, o `lspci` o hardware que ele encontrou, e o `ping` confere se outra máquina da rede responde.

**Instalar.** O `run install` coloca o BooleOS num disco vazio, que depois liga sozinho, sem a ISO.

**Escrever programas pra ele.** O SDK tem um modelo, uma biblioteca C e um guia. Um programa que você compila pode ir pro disco e rodar sem recompilar o sistema.

## Quando algo dá errado

Um programa que falha é fechado e o resto continua rodando. Se o próprio sistema falhar, ou não conseguir ligar três vezes seguidas, ele volta em **Safe Mode**: um menu simples onde dá pra ver o que aconteceu, olhar o disco e reiniciar. O menu de boot também guarda a versão anterior, caso uma nova não funcione na sua máquina.

## Onde ele roda

Num PC com processador x86 de 32 bits, ou em qualquer coisa que emule um. Ele aceita teclado e mouse por PS/2 ou USB, e discos IDE ou SATA.

## Como testar

O jeito mais rápido é no navegador: [teste o BooleOS no site](https://boolesystems.github.io/booleos/try/), sem instalar nada.

Pra rodar na sua máquina, você não precisa compilar nada. Baixe o zip da versão mais nova na [página de releases](https://github.com/BooleSystems/BooleOS/releases), instale o [QEMU](https://www.qemu.org/download/) e siga o `README.txt` que vem dentro. O [guia de início rápido](../docs/quickstart.md) tem os mesmos passos com mais detalhes. No prompt, `help` lista os comandos.

## O que ele não é

Não dá pra usar o BooleOS no lugar do seu sistema do dia a dia. Ele não tem navegador, som nem Wi-Fi, e é testado em emuladores (QEMU e Bochs), ainda não em PCs de verdade. Ele só roda os próprios programas.

Pra rodar programas do BooleOS no Linux ou no Windows, sem máquina virtual, existe o [Balun](https://github.com/BooleSystems/balun).

## Pra onde ele vai

Esta é uma versão candidata da 1.0: da 1.0 em diante, um programa compilado pro BooleOS deve continuar funcionando em todas as versões 1.x seguintes. O [roadmap](ROADMAP.pt-BR.md) diz o que falta.

## Pra quem desenvolve

Como ele funciona, como compilar e como escrever programas pra ele está na [documentação](../docs/README.md). Pra contribuir, leia o [CONTRIBUTING.md](../CONTRIBUTING.md).

## Licença

GPL-3.0-or-later, com uma exceção pra que os seus programas pro BooleOS não precisem ser GPL. As bibliotecas que os programas usam na linkagem e o modelo do SDK são MIT. As versões até a 0.24.2 eram MIT. Detalhes em [LICENSE](../LICENSE).
