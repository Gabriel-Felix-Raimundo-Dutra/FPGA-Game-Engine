# FPGA-Game-Engine
Este repositório contém o back-end de uma "Game Engine" projetada para a placa Altera Cyclone III 3C16 FPGA. Também estão incluídas ferramentas de compilação para a placa, bem como recursos para testar em PC (Windows e Linux).

# Estrutura
Separadas em diferentes pastas estão as ferramentas e códigos fonte da Engine. 

PC_Compiler - Pasta com o script python de compilação para PC.
Uso: python Compiler.py *local do arquivo .C* -o *nome do output*

FPGA_Hexer - Pasta com o script python de compilação para o FPGA.
Uso: python Compiler.py *local do arquivo .C* -o *nome do output*

Source - Pasta com os arquivos back-end a serem sintetizado para o FPGA.

Programs - Pasta com programas de exemplo.

# Disclaimer
Este projeto possui códigos gerados por IA.
A implementação do código gerado passou por inspeção e modificações humanas.
