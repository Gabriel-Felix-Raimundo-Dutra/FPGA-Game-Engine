# FPGA-Game-Engine
Este repositório contém o back-end de uma "Game Engine" projetada para a placa Altera Cyclone III 3C16 FPGA. Também estão incluídas ferramentas de compilação para a placa, bem como recursos para testar em PC (Windows e Linux).

# Estrutura E Uso
Separadas em diferentes pastas estão as ferramentas e códigos fonte da Engine. 

## PC_Compiler
Pasta com o script python de compilação para PC.

Uso: python Compiler.py *local do arquivo .C* -o *nome do output*

## FPGA_Hexer
Pasta com o script python de compilação para o FPGA.

Uso: python Compiler.py *local do arquivo .C* -o *nome do output*
Para utilizar o arquivo .hex gerado, coloque-o na mesma pasta que o arquivo ".qsf" do seu projeto no Quartus.

## ImageToLines
Pasta com o script python para converter sprites para linhas.

Uso: python ImageConverter.py *imagem.png* -e 1 --invert
"-e" - Precisão das linhas sobre a imagem. Quanto menor, mais preciso.
"--invert" - Usado para desenhos brancos em um fundo preto.

## Source
Pasta com os arquivos back-end a serem sintetizado para o FPGA.

## Programs
Pasta com programas de exemplo.
Arquivos .h podem ser compartilhados entre programas, mas os projetos limitam-se a um único arquivo .c por compilação.

prog_cube.c - Simples renderizador de um cubo 3D.

prog_fpga_selftest.c - Programa para testar as funcionalidades da placa FPGA.

prog_kbd_test.c - Programa para testar um teclado conectado pelo cabo ps/2.

prog_nidhogg_duel.c - Jogo de duelos baseado no jogo "Nidhogg".

prog_raycast.c - Jogo 2.5D baseado no jogo "Wolfenstein".

prog_spaceInvaders.c - Recriação do jogo "Space Invaders".

# Requisitos
## Build para FPGA (.hex)
Precisa de toolchain RISC-V 32-bit bare-metal (gcc, objcopy e libgcc com suporte a rv32i / ilp32).

Prefixos buscados, em ordem:
riscv64-elf-, riscv64-unknown-elf-, riscv-none-elf-, riscv32-unknown-elf-

Para outro prefixo, defina a variavel "RISCV_PREFIX" (com o traco no final).

- Linux:
  extraia o xpack-riscv-none-elf-gcc (ex: ~/opt/riscv) e adicione .../bin ao PATH ou instale via terminal o pacote *riscv64-elf-gcc*

- Windows:
  extraia o .zip do xpack-riscv-none-elf-gcc (ex: C:\riscv) e adicione .../bin ao PATH do Windows. *Reabra o terminal.*

## Build para PC (Windows & Linux)
Precisa de compilador C (gcc, cc ou clang), GLFW 3 e OpenGL.

O script usa pkg-config (fallback para -lglfw no Linux e -lglfw3 no Windows) ou as variaveis GLFW_CFLAGS e GLFW_LIBS.

- Linux (Arch):
  sudo pacman -S base-devel pkgconf glfw mesa python

- Linux (Debian/Ubuntu):
  sudo apt install build-essential pkg-config libglfw3-dev libgl-dev python3

- Linux (Fedora):
  sudo dnf install gcc pkgconf-pkg-config glfw-devel mesa-libGL-devel python3

  * Execucao: sessao grafica (X11/XWayland) e OpenGL 2.1+ (evite VMs sem aceleracao 3D).

- Windows:
  1. Instale o MSYS2 em C:\msys64.
  2. No shell MSYS2 MINGW64, rode:
     pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-glfw mingw-w64-x86_64-pkgconf

  3. Adicione C:\msys64\mingw64\bin ao PATH do Windows e instale o Python.
  4. Copie glfw3.dll (e outras DLLs exigidas) de C:\msys64\mingw64\bin para a pasta do game.exe.

  * Alternativa: baixe o .exe pronto nos artifacts do GitHub Actions.

## Image to Lines
- Linux (Arch):
  sudo pacman -S python python-opencv python-numpy

- Linux (Debian/Ubuntu):
  sudo apt install python3-opencv python3-numpy

- Linux (Fedora):
  sudo dnf install python3 python3-opencv python3-numpy

- Windows:
  1. Instale o Python 3 (com "Add python.exe to PATH" marcado).
  2. No terminal, rode:
     pip install opencv-python numpy

## Verificação
python3 --version;
gcc --version;
pkg-config --modversion glfw3;
riscv-none-elf-gcc --version;

# Avisos
Este projeto possui códigos gerados por IA.
A implementação do código gerado passou por inspeções e modificações humanas.
