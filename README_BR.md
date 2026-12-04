# Correção do port de Touhou 6 para PS Vita — porque o original foi vibe coded e precisei consertar eu mesmo

[🇺🇸 English](README.md) | [🇧🇷 Português (Brasil)](README_BR.md)

## Por que este repositório existe:

Basicamente, o Claude (a IA usada para criar o port original para PS Vita) gerou o ícone da "Live Area" do console como uma imagem de 2 bits (128x128). A resolução está correta, mas o ícone da Live Area PRECISA ter uma profundidade de cor de 8 bits.

Por causa desse probleminha, ao tentar instalar o arquivo VPK no PS Vita, a instalação falha e exibe um erro (`0x8010113D`) relacionado a arquivos PNG dentro do pacote. Bastou substituir a imagem por um PNG de 128x128 com 8 bits de profundidade e — pronto — funcionou. É por isso que não gosto de programação feita por IA (ou *vibecoding*), acontecem uns problemas meio estúpidos as vezes.

## Alterações feitas neste *fork*

- **O ícone agora é uma imagem tosca da Reimu**, substituindo aquele ícone lixo gerado por IA que impedia a porra do VPK de funcionar.
- **Os campos `[TITLE]` e `[STITLE]` foram alterados** de "Touhou 6 Vita Native" (um nome bem ruim para um *homebrew*, convenhamos) **para apenas "Touhou 6 EOSD"** — um nome muito mais limpo e com um ar mais oficial.
- **A porra do homebrew agora funciona kkkkkkkk**

Fora essas mudanças, todo o restante permanece idêntico ao original.

## Testes realizados neste *fork*
*(algo que quem "fez" o port original provavelmente nem se deu ao trabalho de fazer)*

- Instalação testada em um PS Vita (OLED) usando o VitaShell 2.02.
- O VPK original apresentava erro `0x8010113D` durante a instalação.
- A substituição do arquivo `sce_sys/icon0.png` por um PNG de 128×128 com 8 bits de profundidade permitiu que o VPK modificado fosse instalado com sucesso.
**Observação:** A causa raiz exata não foi verificada de forma independente além deste teste.

---
## Descrição da versão original (mas traduzida por PT-BR usando o google translate):

# Port nativo de Touhou 6 (EoSD) para PS Vita (th06-vita-native)

Um port não oficial de *Touhou Koumakyou ~ the Embodiment of Scarlet Devil* para o PS Vita.
Ele utiliza a mesma lógica de jogo do port para PSP ([th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native)) e realiza a renderização diretamente via GPU do Vita (GXM).

**Nenhum dado original do jogo está incluído.** Você precisa ter sua própria cópia do jogo para Windows (versão 1.02h).

## Recursos

- Sem *runtime* adicional: o GXM é utilizado diretamente (sem camada OpenGL ES); os *shaders* são pré-compilados e empacotados.
- Basta copiar a pasta do jogo e jogar: não é necessário renomear ou converter arquivos.
- Inclui a fonte Noto Sans JP (licença SIL OFL 1.1); o uso da fonte MS Gothic é opcional.
- MIDI opcional: ao utilizar o arquivo `gm.dls` do Windows, o modo MIDI é reproduzido com os instrumentos do *Microsoft GS Wavetable Synth* (96 vozes).
- Resolução de 640x480 redimensionada para 960x544; o modo de janela (*Window screen mode*) nas opções exibe a proporção 4:3.

## Instalação

1. Instale o arquivo `th06-vita-native.vpk` usando o VitaShell (HENkaku / Ensō).
2. Copie o conteúdo da pasta do seu jogo para `ux0:data/th06/`:
os seis arquivos `紅魔郷??.DAT` (CM, ED, IN, MD, ST, TL) e a pasta `bgm/` (obrigatórios),
além do arquivo `東方紅魔郷.exe` (opcional: na primeira execução, o ícone do jogo será definido na LiveArea).
3. Inicie o jogo. Arquivos ausentes serão listados na tela (pressione START para sair). Opcional: copie `C:\Windows\Fonts\msgothic.ttc` para `ux0:data/th06/` para usar a fonte original.
Opcional: copie `C:\Windows\System32\drivers\gm.dls` para `ux0:data/th06/` e selecione "MIDI" nas opções.
Na primeira execução após esse procedimento, o arquivo `midi-th06.tdsb` (contendo os instrumentos utilizados nas músicas) será gerado; uma tela de progresso será exibida durante esse processo.
Caso o arquivo `gm.dls` não esteja presente, a configuração MIDI reproduzirá a trilha sonora em formato WAV.
Estes arquivos, bem como qualquer material derivado deles, destinam-se exclusivamente ao uso pessoal; não os redistribua.

## Controles (idênticos aos da versão para PSP)

D-pad / alavanca analógica esquerda: movimentação. Botão X: disparar / confirmar. Botão O: usar bomba / cancelar. Botão □ / L / R: modo de foco. Botão △: pular diálogos. START: pausar / abrir menu.

## Desempenho

PS Vita operando a 333 MHz (CPU) / 222 MHz (GPU) — configuração definida pelo próprio jogo. Teste realizado no modo "Normal", com a personagem Reimu, abrangendo as fases 1 a 6 e o ​​final em uma única sessão, utilizando música MIDI (18/10/2026).
Quadros com tempo de processamento superior a 20 ms / total de quadros por fase (incluindo o carregamento):
Fase 1: 17 / 8.990; Fase 2: 3 / 12.473; Fase 3: 11 / 17.382; Fase 4: 5 / 18.733; Fase 5: 8 / 18.567; Fase 6: 17 / 21.772.

## Compilação

Requer o [VitaSDK](https://vitasdk.org/) com seus pacotes padrão (SDL2, SDL2_image, SDL2_ttf, libvita2d, FreeType, libpng, libwebp, bzip2, zlib).

```sh
export VITASDK=/caminho/para/o/vitasdk
cmake -S .
``` -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build
```

## Créditos e licenças

- A adaptação (port): GNU GPL v3.0 ([LICENSE](LICENSE)), seguindo [GensokyoClub/th06](https://github.com/GensokyoClub/th06) (branch *portable*). 
Histórico: GensokyoClub/th06 → kan8223-dotcom/th06_ps3 → kan8223-dotcom/th06-psp-native → esta adaptação.
- `third_party/touhou-modern-vita` e `third_party/touhou_dls_common`: MIT.
- Noto Sans JP: SIL Open Font License 1.1 ([licenses/NotoSansJP/](licenses/NotoSansJP/)).
- Saekaze (anteriormente Swiizyu) — adaptações nativas para Switch ([saekaze/touhou-switch](https://github.com/saekaze/touhou-switch)); a faísca que deu início a esta série de adaptações.
- Bibliotecas vinculadas estaticamente: [THIRD_PARTY.md](THIRD_PARTY.md). Créditos: [CREDITS.md](CREDITS.md).

Este software utiliza o motor de fontes FreeType Project.

Touhou Koumakyou é © Team Shanghai Alice. Esta adaptação não é oficial e não possui vínculo com a Team Shanghai Alice.
