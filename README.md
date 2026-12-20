# Veyrath — Origins 6.0 (prévia)

Atualização sobre a Fase 5.1. No modo solo, Survival é padrão; F6 alterna Creative. A coleta abastece os seis slots existentes (rocha vira tijolo, solo vira grama); mel recupera fome. A energia baixa reduz movimento. Ao esgotar vida, o jogador renasce sem inventário. A destruição em área está desativada no Survival. O céu muda de cor em ciclos de dez minutos; não há iluminação dinâmica do terreno. A rede continua com as regras antigas, sem Survival sincronizado. Não há salvamento, crafting ou modos adicionais nesta prévia.

Mouse relativo no desktop, clique esquerdo quebra, direito coloca, roda seleciona, M/Tab abre rede e libera cursor, F5 alterna câmera. Esc sai da partida quando o painel está fechado. Use --creative para iniciar em Creative. 

```sh
cmake -S . -B build-x11 -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_X11=ON
cmake --build build-x11 --parallel 1 --target Veyrath VeyrathServer
SDL_VIDEO_DRIVER=x11 SDL_VIDEO_FORCE_EGL=1 ./build-x11/Veyrath
```

## Documentação histórica da Fase 5.1 (controles e instruções de patch antigos não se aplicam)

# Veyrath · Fase 5.1

O servidor Linux mantém um único Vale de Âmbar para até oito jogadores. O mundo tem 162 chunks de 16³ blocos. Cada cliente pode andar, pular, construir, abrir a comporta e derrubar a plataforma com os outros jogadores. O modo solo continua disponível.

## Jogue em modo solo

Você começa no cais, com um explorador de capacete amarelo. Olhe para cima ou para baixo e pressione S. Em piso plano a altura dos pés permanece a mesma. Ao ultrapassar a borda do cais, o personagem cai. Espaço pula e F5 alterna a câmera. No celular, use a seta para cima e o ícone da câmera. Outros jogadores aparecem quando outros clientes entram na mesma partida. O modo solo não contém bots.

No Linux, para uma instalação nova, instale os pacotes da seção Linux e execute os comandos abaixo na pasta extraída.

```sh
cmake -S . -B build-x11 -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_X11=ON
cmake --build build-x11 --parallel 1 --target Veyrath VeyrathServer
./build-x11/Veyrath
```

O Linux usa EGL por padrão. Para selecionar explicitamente o X11 no antiX, execute `SDL_VIDEO_DRIVER=x11 SDL_VIDEO_FORCE_EGL=1 ./build-x11/Veyrath`. Para deixar a escolha de GLX a cargo do SDL, use `SDL_VIDEO_FORCE_EGL=0`. Em um notebook de 4 GB, use um único trabalho de compilação.

### Atualização da Fase 5 no antiX

Se a Fase 5 original já está compilada, use o arquivo de atualização separado. Feche o jogo e o servidor antes de atualizar. Na pasta antiga, junto de CMakeLists.txt, coloque Veyrath-5.1.patch e execute o bloco abaixo uma única vez. O primeiro comando verifica se a atualização se aplica. O segundo modifica os fontes. Se tiver feito mudanças próprias, salve uma cópia antes. O diretório build-x11 é reaproveitado.

```sh
patch --dry-run --forward -p1 < Veyrath-5.1.patch &&
patch --forward -p1 < Veyrath-5.1.patch &&
cmake --build build-x11 --parallel 1 --target Veyrath VeyrathServer &&
./build-x11/Veyrath
```

Os comandos seguintes usam build/linux como exemplo. Substitua por build-x11 caso tenha compilado nessa pasta. O servidor e todos os clientes devem estar na versão 5.1. Mudou o protocolo de entrada para separar pulo e movimento horizontal.

## Comece no mesmo computador

Execute os comandos a partir da pasta extraída. Você precisa de CMake 3.22 ou superior e de um compilador C++20. Se ainda não instalou as dependências gráficas, consulte a seção Linux abaixo.

```sh
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux --parallel 1
./build/linux/VeyrathServer
```

Deixe o servidor rodando. Em outro terminal, na mesma pasta, execute a linha abaixo. Repita em mais um terminal para abrir o segundo jogador.

```sh
./build/linux/Veyrath --connect 127.0.0.1
```

O primeiro jogador vê a comporta central de âmbar na mira. Peça ao segundo para quebrá-la. Os dois devem ver a mesma água escoando. Quebre o âmbar à direita do reservatório para soltar a plataforma. Feche um cliente e entre de novo. A partida continua enquanto o processo do servidor estiver ativo.

## Jogue na mesma rede Wi-Fi

1. No computador Linux, use `ip -4 -br addr` para localizar o IPv4 da interface ligada à rede dos jogadores. Ignore o endereço de loopback. No exemplo abaixo, substitua `192.168.1.40` pelo IPv4 real do computador.
2. Se o servidor de teste estiver ligado, encerre-o com Ctrl+C. Isso encerra a partida anterior. Inicie o novo processo já com o endereço de rede desejado.
3. No celular ou em outro computador conectado à mesma rede, abra o jogo e selecione **REDE** no canto superior esquerdo. Digite o IPv4 do computador e toque em **ENTRAR**.

```sh
./build/linux/VeyrathServer --bind 192.168.1.40:24680
```

O cliente aceita `192.168.1.40` ou `192.168.1.40:24680`. A porta padrão é 24680/UDP. No Linux também é possível usar `./build/linux/Veyrath --connect 192.168.1.40:24680`. Se não entrar, confira se o servidor está ouvindo no IP correto, se a porta UDP é permitida entre os dispositivos e se a rede Wi-Fi isola clientes.

A interface mostra seu número, a ocupação da sala e a estimativa de ida e volta em milissegundos. Toque no indicador de rede para sair e recuperar a sessão solo. A partida online continua enquanto o menu está aberto. Após perda de conexão, use o menu para tentar novamente. Como o mundo fica em memória, desligar o servidor descarta as alterações da partida.

**Escopo.** Use uma rede local de confiança. O protótipo usa IPv4 e não tem contas, senha, criptografia, moderação ou salvamento em disco. Todos os participantes têm permissão para editar o terreno, inclusive com a ferramenta de destruição em área. Mantenha o servidor fora da internet pública.

## Servidor dedicado sem interface

O servidor só precisa da ferramenta de compilação. Os fontes POSIX do ENet 1.3.18 estão incluídos com a licença MIT em `third_party/enet/LICENSE`. Essa configuração dispensa SDL3, driver gráfico e downloads na etapa do CMake.

```sh
sudo apt-get install build-essential cmake ninja-build
cmake -S . -B build/server -G Ninja -DVOXEL_SERVER_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/server --parallel 1
ctest --test-dir build/server --output-on-failure
./build/server/VeyrathServer
```

## Como a rede funciona

| Componente | Comportamento |
| --- | --- |
| Servidor | Atualiza o movimento a 60 Hz, executa a física a 12 Hz e publica posições a 20 Hz. |
| Entrada | O cliente envia eixos e orientação até 30 vezes por segundo. O servidor normaliza o movimento, limita a velocidade a seis blocos por segundo e interrompe o deslocamento ao perder comandos por cerca de 250 ms. |
| Edição | O servidor refaz o raycast a partir da posição que simulou e confere a célula, a face, o material atingido, o alcance e o espaço selecionado. Duas ações concorrentes que encontram alvos diferentes recebem resultados distintos. |
| Intervalos | O servidor exige 100 ms após uma edição comum e 500 ms após destruição em área. |
| Canal 0 | O ENet entrega, em ordem e com confirmação, o mapa inicial, o comando de pulo, as edições, os resultados e os lotes de alterações. |
| Canal 1 | Comandos de movimento e estados dos avatares usam mensagens sequenciadas sem retransmissão. |
| Entrada tardia | O jogador recebe todos os chunks da última revisão publicada. Depois, cada lote inclui apenas os chunks modificados, com alterações esparsas ou dados completos. O cliente aplica o lote ao receber a confirmação de fim da revisão. |
| Renderização | A visão local gira imediatamente. A posição vem do servidor e é interpolada em uma janela de 50 ms. Os corpos visíveis compartilham uma chamada de desenho, com teste de profundidade. Uma segunda chamada projeta sombras de contato sob os pés. |

A simulação online roda só no servidor. O cliente mantém o mapa solo separado para poder voltar a ele. A ação da picareta só altera a réplica quando chega a atualização autorizada. Se o alvo mudou ou ainda está no intervalo de espera, a interface mostra **ACAO RECUSADA**. O servidor valida o contato com o piso antes do salto e resolve colisões contra o terreno. Jogadores podem se cruzar. Uma edição não pode colocar um bloco no espaço ocupado por um jogador. Não há previsão de movimento local nem compensação de latência.

Para experimentar os controles de celular no Linux, use `./build/linux/Veyrath --touch --menu`. Acrescente `--portrait` para o formato vertical. O modo `--demo` é voltado à cena solo e não altera o servidor.

## Arquivos principais

| Arquivo | Conteúdo |
| --- | --- |
| `src/server.cpp` e `src/net/server.hpp` | Servidor dedicado, sessões, validação, simulação e distribuição de alterações |
| `src/net/client.hpp` | Conexão, cópia do mundo e interpolação |
| `src/net/protocol.hpp` | Protocolo binário, compactação e leitura dos pacotes |
| `src/connect_ui.hpp`, `src/labels.hpp` e `src/avatars.hpp` | Menu, fonte de pixel e modelos dos exploradores |
| `tests/network.cpp` | Testes com datagramas UDP reais em loopback |
| `src/player.hpp` | Movimento em plano horizontal, salto, gravidade, caixa de colisão e câmera em terceira pessoa |
| `src/physics.hpp` | Passo fixo, fila de água, busca de apoio e deslocamento de estruturas |
| `src/controls.hpp` | Joystick, rastreamento dos dedos e barra de materiais |
| `src/hud.hpp` | Interface vetorial e ícones com o atlas do terreno |
| `src/raycast.hpp` | Raycast DDA, seleção, remoção e colocação |
| `src/world.hpp` | Blocos, chunks, acesso a vizinhos e marcação de alterações |
| `src/mesh.hpp` | Remoção de faces internas e Greedy Meshing |
| `src/frustum.hpp` | Seis planos de recorte e teste da caixa delimitadora de cada chunk |
| `src/atlas.hpp` | Atlas de 64 × 64, 14 texturas originais de 16 × 16 e cinco níveis de mipmap |
| `src/renderer.hpp` | Shaders, buffers, descarte e contadores de desenho |
| `src/scene.hpp` | Geração determinística do terreno e da ponte |
| `src/camera.hpp` e `src/main.cpp` | Câmera, janela, ciclo de vida e diagnóstico |
| `tests/` | Testes de física, geometria, interação e renderização |
| `CMakeLists.txt` e `cmake/` | Configuração das três plataformas e geração do projeto Gradle |

Execute os comandos a partir da pasta que contém o CMakeLists.txt. A primeira configuração do cliente gráfico precisa de internet para buscar a SDL. Use CMake 3.22 ou superior. Em máquinas com pouca memória, mantenha o limite de dois trabalhos simultâneos ou reduza para um.

## Linux · antiX, Debian ou Ubuntu com X11

Em uma sessão gráfica com suporte a EGL e OpenGL ES 3.0 ou superior, instale as dependências.

```sh
sudo apt-get update
sudo apt-get install build-essential cmake ninja-build pkg-config ca-certificates \
    libgles-dev libegl-dev libgl-dev libx11-dev libxext-dev libxrandr-dev \
    libxcursor-dev libxfixes-dev libxi-dev libxss-dev
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux --parallel 1
./build/linux/Veyrath
```

Se já tiver o pacote de desenvolvimento da SDL3 3.2 ou superior, adicione `-DVOXEL_SYSTEM_SDL=ON` à configuração. Em uma instalação sem sudo, instale os pacotes como administrador e volte ao usuário normal para compilar.

Para verificar a câmera inicial, execute `./build/linux/Veyrath --test`. O teste compara o quadro inteiro com e sem culling e verifica se o número de chamadas caiu. O retorno 0 indica sucesso. Em Mesa com suporte a renderização fora da tela, use também o comando abaixo.

```sh
SDL_VIDEO_DRIVER=offscreen EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    ./build/linux/Veyrath --test
```

## Android · arm64-v8a

Instale Android Studio, JDK 17, Android SDK 35, NDK 28.2.13676358 (r28c) e CMake 3.22.1 pelo SDK Manager. Configure ANDROID_HOME para a pasta do SDK e JAVA_HOME para o JDK se usar o terminal. O projeto usa Android 7.0 ou posterior (API 24+) e requer ES 3.0 ou superior.

```sh
cmake -P cmake/Android.cmake
cd build/android
./gradlew --max-workers=2 assembleDebug
```

O primeiro comando gera o projeto uma vez. Você pode abrir a pasta gerada no Android Studio e usar Run. Para recompilar pelo terminal, repita apenas o comando do Gradle dentro de build/android. O APK de depuração fica em `app/build/outputs/apk/debug/app-debug.apk`. O projeto gerado referencia os fontes na raiz, então mantenha a estrutura de pastas. A SDLActivity fornece a entrada Java exigida pelo Android. A cena e a câmera são C++20.

Para compilar somente as bibliotecas nativas, sem gerar o APK, use os comandos abaixo na raiz do projeto com o Ninja instalado.

```sh
cmake -S . -B build/ndk -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_HOME/ndk/28.2.13676358/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release
cmake --build build/ndk --target Veyrath --parallel 1
```

## iOS · arm64

Use macOS com Xcode e um SDK que inclua OpenGLES.framework. A Apple marcou OpenGL ES como obsoleto no iOS 12. O contexto nativo desta fase usa ES 3.0. Android e Linux tentam ES 3.2 e, se a criação falhar, ES 3.0. Os shaders usam o conjunto comum GLSL ES 3.00.

```sh
cmake -S . -B build/ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
open build/ios/Veyrath.xcodeproj
```

Selecione o alvo Veyrath, ajuste o identificador do app e a equipe em Signing & Capabilities, escolha o iPhone conectado e use Run. Para verificar a compilação sem assinar, execute na raiz do projeto a linha abaixo.

```sh
cmake --build build/ios --config Release --target Veyrath --parallel 1 -- CODE_SIGNING_ALLOWED=NO
```

## Controles

| Ação | Android e iOS | Linux no modo padrão |
| --- | --- | --- |
| Rede | Indicador no canto superior esquerdo | M ou Tab |
| Andar | Joystick esquerdo | W, A, S e D |
| Mudar a visão | Arrastar na área livre | Arrastar com o botão esquerdo ou usar as setas |
| Pular | Tocar na seta para cima | Espaço |
| Alternar primeira e terceira pessoa | Ícone da câmera | F5 |
| Quebrar | Tocar na picareta | Clique esquerdo sem arrastar ou F |
| Colocar | Tocar no cubo com sinal de adição | Clique direito ou G |
| Destruir em área | Botão laranja superior direito | X |
| Escolher material | Tocar em um dos seis blocos | Teclas 1 a 6, roda do mouse ou clique na barra |

A barra contém grama, tijolo, âmbar, madeira, jade e água. A mira tem alcance de oito blocos. O personagem anda na horizontal. A inclinação da câmera afeta só a visão e a mira. A colocação exige uma célula vazia fora do corpo do jogador. Os dedos podem controlar movimento, visão e edição ao mesmo tempo.

F2 alterna a interface de toque. F3 alterna o frustum culling. R reposiciona a câmera no modo solo e restaura apenas a direção da visão no modo online. Esc fecha primeiro o menu e depois o jogo. O título mostra a fila de água no modo solo e a revisão do mapa no modo online. As edições ficam na memória durante a partida.

## Personagem

A simulação usa 60 passos por segundo no solo e no servidor. O corpo mede 0,68 × 1,85 × 0,68 bloco, com os olhos a 1,60 bloco dos pés. O controle combina frente e direita horizontais e limita diagonais a 6 blocos/s. O impulso de 8,2 blocos/s e a gravidade de 24 blocos/s² permitem subir um bloco por salto. Um toque curto é guardado até o próximo passo. Um novo salto no ar é ignorado.

A caixa de colisão desliza separadamente nos eixos X, Z e Y. O mundo é fechado nas bordas. Água permite a passagem do corpo. Ainda não há natação, dano de queda ou colisão entre jogadores. Se uma estrutura cair sobre o personagem, o jogo tenta retirá-lo para uma superfície livre próxima.

A câmera em terceira pessoa recua por cima do ombro e encurta a distância se houver obstáculos. Perto demais da parede, ela passa temporariamente à visão dos olhos. A mira sempre parte dos olhos e o centro da imagem acompanha o alvo. Para iniciar diretamente em primeira pessoa com a luva visível, passe `--first-person`.

## Funcionamento da física

### Água

Cada célula contém ar, um sólido ou uma quantidade de água de um a oito oitavos de bloco. O nível usa o mesmo byte dos outros materiais. A simulação é um autômato celular com atualizações em ordem de fila. A transferência vertical tem prioridade. Na horizontal, vizinhos com diferença de dois ou mais níveis dividem a diferença. Uma unidade isolada pode descer por uma borda. A direção inicial varia a cada passo. As bordas externas são fechadas.

A água é finita. O fluxo conserva volume, e a edição manual com picareta e cubo pode remover e adicionar água. Diferenças de um nível podem permanecer em repouso. O reservatório pode manter água depois que o fluxo para. O modelo não simula pressão contínua, sifões ou ondas.

O motor processa até 2.048 entradas de água por passo. Uma célula alterada acorda os vizinhos. Células em repouso deixam a fila. Novas entradas ficam para processamento posterior. O primeiro carregamento percorre o mundo para encontrar água e possíveis estruturas suspensas.

### Sustentação e destruição

Depois de uma edição, uma busca iterativa parte da região alterada. O apoio exige uma cadeia de faces sólidas até a camada Y=0. Contato apenas por aresta ou canto não sustenta um bloco. Uma única ligação por face consegue segurar toda uma estrutura. Ao perder o último caminho, o componente desce uma célula por passo até recuperar apoio. A ordem de baixo para cima preserva a geometria e desloca o líquido ocupado pela estrutura.

Os materiais sólidos seguem a mesma regra, incluindo areia e folhas. Não há cálculo de resistência por material, rotação de corpos, aceleração ou dano por impacto. A ferramenta de área remove até 33 células sólidas por uso e deixa o líquido fluir. Tanto a destruição individual quanto a de área usam o raycast a partir dos olhos, inclusive nas fronteiras de chunks.

### Integração

Depois de gerar a cena, chame `physics.init(world)` uma vez. Use `world.set` para alterações externas. A simulação recebe o intervalo em segundos com `physics.advance(world, segundos)`. Para testes determinísticos, `physics.tick(world)` executa um passo. A física roda a 12 Hz com limite de três passos acumulados por quadro. Atrasos mais longos são descartados para limitar trabalho após pausas.

O mesher representa o nível de água em oitavos no oitavo byte de cada vértice. A água é opaca e compartilha atlas, shader e chamada de desenho com o terreno. Para malhas densas, o buffer de índices compartilhado pode migrar de 16 para 32 bits. A malha é reconstruída somente nos chunks marcados, depois dos passos de física do quadro.

## Verificação

```sh
ctest --test-dir build/linux --output-on-failure
cmake --build build/linux --target VeyrathRenderTests --parallel 1
./build/linux/VeyrathRenderTests
./build/linux/Veyrath --test --touch
./build/linux/Veyrath --test --touch --demo --portrait
```

O CTest executa testes de rede, movimento, geometria, interação e física. O controlador é exercitado de 20 a 144 quadros/s, com inclinações extremas, colisão com paredes e teto, degraus, salto, queda e câmera próxima de obstáculos. O teste de rede abre portas efêmeras no IPv4 de loopback. Ele verifica a codificação, entrada tardia, reconexão, alterações, velocidade máxima e oito participantes disputando o mesmo mundo. Dois deles tentam remover o mesmo bloco e o teste exige uma única edição aceita e réplicas idênticas após o escoamento. Inclui volume, limites e repouso da água, deslocamento de líquido por sólidos, pilares redundantes, travessias de chunks nos três eixos nos testes combinados, raio de destruição, limites da fila e passos equivalentes a 30 e 60 FPS. Os testes gráficos usam um contexto OpenGL ES e incluem um salto completo com projeção da sombra e troca de visão. Eles comparam 18 vistas com e sem culling, simulam 16 passos com reconstrução de malha e exercitam a troca para índices de 32 bits.

Para capturar uma imagem, use `--capture`. O programa salva Veyrath-Fase5.1.bmp e encerra. Com `--connect`, inclua `--wait-players 2` para aguardar o segundo jogador antes da captura ou do teste. Em conjunto com `--demo`, a captura e o teste avançam seis passos da cena alterada.

## Desempenho mobile e limites

A cena inicial em 960 × 600 enviou 79 chunks e 13.110 quads em terceira pessoa no Mesa llvmpipe. Em terceira pessoa, o avatar, sua sombra e a interface acrescentam uma chamada cada. A busca por obstáculos da câmera é limitada a 48 amostras por quadro. Os quatro mapas de bits da simulação ocupam cerca de 324 KiB para esse mundo, além das filas e vetores de trabalho. A busca estrutural e a reconstrução de malhas são síncronas. Grandes colapsos podem causar picos de CPU e de memória. O limite da fila controla apenas a água.

No celular conectado, a cópia adicional de 663.552 células usa 648 KiB, além dos buffers de rede e dos lotes pendentes. A entrada na partida exige receber o mapa e montar as malhas. Em Wi-Fi com latência alta, confirme se o alvo continua na mira antes de editar. As frequências de simulação não são uma medição de FPS.

A validação incluiu Linux com Mesa em modo sem janela e OpenGL ES 3.2 e 3.0, servidor dedicado, uma partida com dois clientes UDP, um teste com oito clientes de rede e compilação nativa Android ARM64 pelo NDK r28c. Os testes de rede ocorreram no mesmo computador. O projeto Android inclui a permissão INTERNET. A configuração do Xcode inclui uma descrição de acesso à rede local. A execução desta revisão numa sessão X11 real, o APK, o Xcode, o consumo de bateria, o desempenho e os gestos em hardware físico ainda precisam de validação. A recuperação após perda total do contexto gráfico permanece pendente.
