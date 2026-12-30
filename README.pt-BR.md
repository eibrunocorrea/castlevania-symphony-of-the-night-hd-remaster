<h1 align="center">Symphony of the Night HD Remaster</h1>

<p align="center">
  Um projeto de fã, não oficial. Gratuito e sem fins lucrativos.
</p>

<p align="center">
  <a href="../../releases"><img src="https://img.shields.io/badge/vers%C3%A3o-0.4.0-8b1e2d" alt="Versão 0.4.0"></a>
  <a href="CHANGELOG.md"><img src="https://img.shields.io/badge/mudan%C3%A7as-o%20que%20entrou-3b3552" alt="Lista de mudanças"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/c%C3%B3digo-AGPL--3.0-3b3552" alt="Código sob a AGPL-3.0"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Português do Brasil</b></p>

<p align="center">
  <picture>
    <source media="(max-width: 600px)" srcset="docs/media/opening-still.jpg">
    <img src="docs/media/opening.webp" alt="Richter diante do Drácula na sala do trono de Symphony of the Night. Uma linha clara cruza a tela: de um lado, a pixel art de 1997; do outro, a arte nova em HD do mesmo instante.">
  </picture>
</p>

*Castlevania: Symphony of the Night* (SOTN, PlayStation, 1997) rodando nativo no Mac, e no Windows e no Linux em beta, com os heróis, muitos chefes e inimigos e as duas primeiras áreas repintados em HD. Não tem emulador: é o código do jogo original, reconstruído em C e compilado para o seu computador. Uma tecla leva você de volta a 1997, até no meio de uma luta.

> [!IMPORTANT]
> **Tudo aqui se apoia no [sotn-decomp](https://github.com/Xeeynamo/sotn-decomp).** Xeeynamo e dezenas de colaboradores passaram anos transformando o jogo de volta em código-fonte. Sem eles não existe port nem remaster. Ele roda graças ao [psyz](https://github.com/Xeeynamo/psyz), também do Xeeynamo. Todos os nomes estão em [CREDITS.md](CREDITS.md). Nenhum dos dois projetos participou deste, e nenhum o endossa.

## Como jogar

Você precisa de duas coisas: um **Mac com Apple Silicon** (ou Windows ou Linux, em beta) e **o seu próprio disco do jogo**, a versão americana de PlayStation (`SLUS-00067`), em um arquivo `.cue` com os `.bin` ao lado. Não há nenhum arquivo do jogo neste repositório.

No Mac, as ferramentas vêm com `xcode-select --install` e `brew install cmake go rust`. No Linux, o script diz o que instalar com apt, dnf ou pacman. Depois:

```sh
git clone https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster.git
cd castlevania-symphony-of-the-night-hd-remaster
./play.sh "/caminho/do/seu/jogo.cue"
```

**No Windows 10 ou 11** não há nada para instalar antes: [baixe o arquivo ZIP](../../archive/refs/heads/main.zip), descompacte em uma pasta de nome curto, como `C:\sotn`, e abra o `play.bat` com dois cliques. Ele traz as ferramentas, pergunta onde está o seu `.cue` e faz o resto. As ferramentas ficam em `C:\sotn-msys2`, 3 GB: para tirá-las, apague essa pasta. Onde esta página diz `./play.sh`, escreva `play.bat`. [Mais sobre o Windows (em inglês)](BUILDING.md#windows).

<img src="docs/media/windows.jpg" width="560" alt="O jogo em uma janela do Windows 11: Alucard golpeia no corredor da entrada, com zumbis surgindo atrás dele.">

**A arte nova vem num pacote à parte** (uns 2,4 GB, em dois arquivos), e o script baixa sozinho, da [release](../../releases). O jogo é a parte que você precisa ter.

Na primeira vez, o script também confere as ferramentas e o disco, tira o jogo do disco e compila. Aí abre a tela de título. Levou uns 2 minutos num Mac mini M4, mais o download, e ocupa uns 5,5 GB de disco. Depois disso, `./play.sh` só abre o jogo.

`./play.sh --no-art` joga com a arte de 1997, e `./play.sh --update` traz a versão mais nova. O resto está em [BUILDING.md](BUILDING.md) (em inglês).

Para jogar com o Alucard, comece um New Game com qualquer nome. O nome `RICHTER` joga com o Richter, e `MARIA` com a Maria, que [pede também um disco de PSP](#jogar-com-a-maria).

| Sistema | |
|---|---|
| macOS em Apple Silicon | o sistema principal, onde o port é feito |
| Linux x86-64 | beta, testado em uma placa NVIDIA, por roteiros e sem a janela na tela. Conte como foi |
| Steam Deck, WSL | deve funcionar, sem teste |
| Windows 10 e 11, x86-64 | beta, testado em dois computadores com Windows 11 (GeForce RTX 3080 e RTX 4070 Ti), com o jogo jogando sozinho e ninguém no controle. Precisa de placa de vídeo com Vulkan. [Conte como foi](../../issues/new/choose) |

**Problema conhecido da versão 0.4.0, só no Windows:** o jogo fecha quando você entra na sala do Belzebu, no Laboratório de Necromancia do castelo invertido. A próxima versão corrige. Até lá, deixe essa sala para depois.

**Problema conhecido da versão 0.4.0:** de vez em quando, o jogo fecha quando você abre o mapa logo depois de entrar numa sala nova ou em outra área. Vimos no Linux, e o Windows e o macOS têm o mesmo código. A próxima versão corrige. Até lá, espere dois segundos antes de abrir o mapa. O que você salvou antes de ele fechar não se perde.

**Nesta página:** [os heróis](#três-heróis-alucard-richter-e-maria) · [o castelo](#o-castelo) · [os chefes](#os-chefes) · [a galeria](#a-galeria) · [como a arte é feita](#do-sprite-à-pintura) · [o que falta](#o-que-ainda-falta) · [próximos passos](#próximos-passos) · [créditos](#créditos-e-direitos)

## Antes e depois

Cada clipe foi jogado duas vezes no próprio jogo, com os mesmos botões, uma com cada arte: o que você compara é o mesmo quadro. Fora do jogo só entraram os rótulos, o recorte, o laço e a linha que varre a tela.

As cenas foram armadas com comandos de teste: o lugar, o equipamento e, no demônio, quanta vida o Drácula ainda tinha.

## Três heróis: Alucard, Richter e Maria

### Alucard

Todos os movimentos e todas as formas: o lobo, o morcego, a névoa e a Axe Armor. Aqui, a Crissaegrim contra um Warg.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/alucard-still.jpg">
  <img src="docs/media/alucard.webp" alt="Alucard corre pelo corredor da entrada e derruba um lobo gigante, enquanto uma linha clara troca a arte de 1997 pela nova.">
</picture>

### Richter

O conjunto inteiro de golpes, com um Vampire Killer que agora é uma corda trançada do cabo à estrela e se curva pelos mesmos pontos do original.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/richter-still.jpg">
  <img src="docs/media/richter.webp" alt="Lado a lado, 1997 e HD: Richter estala o Vampire Killer num lobo gigante e depois gira o chicote em volta de si.">
</picture>

### Jogar com a Maria

Dá, sim. Ela vem da versão de PSP, *The Dracula X Chronicles*, então ela pede também o seu próprio disco europeu de PSP (`ULES-00841`). Sem ele, o jogo compila sem ela.

```sh
./play.sh --psp "/caminho/do/psp.iso"
```

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/maria-still.jpg">
  <img src="docs/media/maria.webp" alt="Lado a lado, 1997 e HD: Maria solta a coruja branca, que ataca e volta para a mão dela.">
</picture>

## O castelo

As salas são repintadas sobre a mesma colisão e as mesmas portas, camada por camada: as janelas continuam abrindo e o relâmpago continua iluminando as paredes.

### O prólogo

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/prologue-still.jpg">
  <img src="docs/media/prologue.webp" alt="Richter sobe a escada quebrada do prólogo sob uma lua vermelha e entra no salão, enquanto uma linha clara troca as salas de 1997 pelas pintadas.">
</picture>

### O corredor da entrada

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/corridor-still.jpg">
  <img src="docs/media/corridor.webp" alt="Alucard parado no corredor da entrada enquanto uma linha clara troca, devagar, a sala de 1997 pela pintada.">
</picture>

## Os chefes

### Drácula

"What is a man?" A conversa do prólogo, com os retratos.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/dracula-still.jpg">
  <img src="docs/media/dracula.webp" alt="Lado a lado, 1997 e HD: Drácula fala do trono e joga a taça fora enquanto Richter escuta, com o retrato de quem fala no alto.">
</picture>

Vença, e ele deixa de ser homem.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/demon-still.jpg">
  <img src="docs/media/demon.webp" alt="Lado a lado, 1997 e HD: Drácula se desfaz em chamas e um demônio enorme, com asas, surge no lugar dele, enquanto a sala do trono se parte em pedaços.">
</picture>

### A Morte

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/death-still.jpg">
  <img src="docs/media/death.webp" alt="Lado a lado, 1997 e HD: a Morte flutua diante de um vórtice azul, arranca o equipamento do Alucard e desaparece.">
</picture>

### Slogra e Gaibon

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/slogra-gaibon-still.jpg">
  <img src="docs/media/slogra-gaibon.webp" alt="Lado a lado, 1997 e HD: Gaibon desce do céu ao lado de Slogra, que atira com a lança.">
</picture>

### E se o Richter perder

No prólogo, a Maria de doze anos vem correndo salvá-lo. Ela também tem arte nova.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/child-maria-still.jpg">
  <img src="docs/media/child-maria.webp" alt="Lado a lado, 1997 e HD: a Maria menina entra correndo, vê o Richter no chão e se ajoelha para rezar.">
</picture>

## A galeria

### Os onze retratos das conversas

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/portraits-phone.jpg">
  <img src="docs/media/portraits.jpg" alt="Os onze retratos das conversas, 1997 ao lado do HD: Alucard, Richter, Maria, Drácula, a Morte, Richter possuído, Lisa, Succubus, o Bibliotecário, o Barqueiro e Shaft.">
</picture>

### Os inimigos da entrada

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/enemies-phone.jpg">
  <img src="docs/media/enemies.jpg" alt="Inimigos da entrada do castelo como aparecem no jogo, 1997 ao lado do HD: zumbi, zumbi sangrento, Bone Scimitar, dois tipos de homem-peixe, morcego, cavaleiro da coruja, Blade, Gurkha e Warg.">
</picture>

### Os itens

Alguns dos ícones do inventário. São 272 no total.

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/icons-phone.jpg">
  <img src="docs/media/icons.jpg" alt="Vinte e quatro ícones do inventário, 1997 ao lado do HD: espadas, escudos, armaduras, capas, anéis, relíquias, poções e comida.">
</picture>

### A loja da Biblioteca

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/shop-phone.jpg">
  <img src="docs/media/shop.jpg" alt="O Bibliotecário na mesa e a lista do que ele vende, 1997 ao lado do HD: as molduras, as letras, a poção na mesa e os dois personagens.">
</picture>

## Do sprite à pintura

<picture>
  <source media="(max-width: 600px)" srcset="docs/media/how-phone.jpg">
  <img src="docs/media/how.jpg" alt="A Morte três vezes na mesma pose: o sprite de 1997, a pintura sobre o contorno do sprite e a pintura no jogo rodando.">
</picture>

A pose, o tamanho e o lugar na tela vêm do sprite de 1997. A pintura tem de caber em cima dele, senão os golpes não pareceriam certos.

As pinturas partem dos sprites originais e da arte oficial do jogo. Foram geradas com uma ferramenta de imagem por IA e depois corrigidas e encaixadas no jogo quadro a quadro. Não foram pintadas à mão.

## O que o port faz: tela larga, resolução 8x, salvar em qualquer lugar

* **O mesmo jogo por baixo.** A arte muda o que se desenha, não o que acontece. Em cada clipe acima, o registro que o jogo escreve a cada 20 quadros foi comparado entre as duas partidas, e deu igual.
* **Antes e agora numa tecla.** <kbd>F10</kbd> troca os personagens e <kbd>F3</kbd> troca as salas.
* **Alta resolução**, até 8 vezes a original, também com a arte original.
* **Tela larga** no <kbd>F2</kbd>.
* **Salvar em qualquer lugar** com <kbd>F5</kbd>, e voltar com <kbd>F9</kbd>.
* **Uma vista 3D** no <kbd>F8</kbd>, só porque sim.

## O que ainda falta

A maior parte das salas e quase todo o castelo invertido. Esta é a versão 0.4.0, e é melhor você saber disso antes de compilar.

| | Arte nova na 0.4.0 |
|---|---|
| Alucard, com o lobo, o morcego, a névoa e a Axe Armor | sim |
| Richter, com o chicote e a cruz | sim |
| Maria | sim, com todos os animais |
| Maria menina, no prólogo | sim, com os quatro guardiões que atendem a ela |
| Os cinco familiares | sim |
| Drácula no prólogo | sim, como homem e como demônio |
| Salas | o prólogo, a entrada do castelo inteira, o Laboratório de Alquimia inteiro (23 salas) e as salas de salvar do castelo normal |
| Outros chefes | a Morte, Slogra e Gaibon, a Succubus (com nudez parcial), o Doppelganger, o Hippogryph, o Lobisomem e o Minotauro, Cerberus e Granfaloon. Scylla, menos a mulher. Olrox, a forma verdadeira dele e o esqueleto do fim. Shaft, sem a esfera |
| Inimigos, área por área | a entrada do castelo, o Laboratório de Alquimia, a Galeria de Mármore, a Muralha Externa, a Biblioteca e a Capela Real, com uma exceção aqui e ali, como a Hunting Girl, que só tem a espada nova |
| Aposentos de Olrox, Coliseu e Torre do Relógio | uma parte dos inimigos, como o Blade Master, o Valhalla Knight, o Hammer, o Grave Keeper, os prisioneiros e a Vandal Sword |
| Castelo invertido | seis inimigos só dele, como o Jack O'Bones e o Cave Troll, e os que também vivem nas áreas acima. As salas e os chefes, não |
| Personagens que conversam | os onze retratos. Nas salas, também o Bibliotecário, o Barqueiro e a Succubus |
| Armas, itens e magias | uma parte: os escudos e as magias deles com a Shield Rod, as espadas de duas mãos, as clavas e varas, as armas de arremesso, as 41 comidas e todos os 272 ícones do inventário |
| Barras de vida, caixa de conversa, menus e mapa | sim, com as telas de título, de save, de nome e de Game Over, a loja do Bibliotecário e os avisos das portas e das relíquias |
| Todo o resto | não, continua como em 1997 |

## Próximos passos

Nesta ordem, sem datas:

1. As salas da Galeria de Mármore e os chefes que faltam.
2. O resto do castelo, área por área, e depois o invertido.
3. As áreas que só a versão de Sega Saturn tinha.
4. A luta contra a Maria, da versão de PSP.

O que entra em cada versão está na [lista de mudanças](CHANGELOG.md) (em inglês).

## Perguntas

**Existe um remake de Symphony of the Night?**
Oficial, não: até dezembro de 2026, a Konami não anunciou nenhum. Este projeto também não é um remake. Um remake faz o jogo de novo, do zero. Aqui o jogo é o de 1997, com o código reconstruído e a arte repintada por cima, então as salas, os inimigos, o dano e o ritmo são os mesmos.

**Isto é emulador, decompilação ou recompilação?**
É um port nativo feito a partir de uma decompilação: o código de máquina do disco virou C de novo, e esse C é compilado para o seu computador. A recompilação traduz o código de máquina automaticamente, e o emulador imita o console enquanto você joga.

**Dá para usar a arte nova num emulador, como pacote de texturas HD?**
Não. Ela é feita para este port, quadro a quadro, e os emuladores não a leem.

## Créditos e direitos

* **O jogo pertence à Konami.** *Castlevania*, *Symphony of the Night*, os personagens, a arte e a música são da Konami. Este projeto não é feito, aprovado nem patrocinado pela Konami, e não tem a permissão dela.
* **O código** vem do [sotn-decomp](https://github.com/Xeeynamo/sotn-decomp) e dos seus colaboradores, e o port roda sobre o [psyz](https://github.com/Xeeynamo/psyz). Veja [CREDITS.md](CREDITS.md).
* **Sem fins lucrativos.** Nada é vendido, não há anúncios e doações não são aceitas.
* **Licença.** O código está sob a [AGPL-3.0](LICENSE), e as partes de outros projetos mantêm as licenças delas. Nenhuma licença daqui cobre o jogo, os personagens ou as marcas.

O texto completo está em [DISCLAIMER.md](DISCLAIMER.md) (em inglês). Se você ama este jogo, compre: é também o que você precisa para jogar isto.
