# Resolume Active Glow

Primeira prova de conceito para Windows 10 + Resolume Arena 7.22.

## O que esta versão testa
- Sobreposição transparente, sempre acima do Resolume e que não bloqueia cliques.
- Acompanha a posição e o tamanho da janela do Resolume.
- Recebe datagramas UDP na porta **7001** e registra endereços OSC em `ActiveGlow-OSC.log`.
- **F8**: mostra/oculta a máscara.
- **ESC**: encerra o programa.

> Versão de diagnóstico: o retângulo azul é demonstrativo e ainda não representa clips ativos. Primeiro vamos confirmar a sobreposição e descobrir as mensagens OSC reais enviadas pelo Arena; depois faremos o mapeamento das células da grade.

## Teste
1. Baixe o artefato `Resolume-Active-Glow-Windows` na execução do GitHub Actions.
2. Extraia e execute `ResolumeActiveGlow.exe`.
3. Abra o Resolume Arena. O retângulo demonstrativo deve aparecer sobre a janela.
4. F8 oculta/mostra; ESC fecha.
5. Configure a saída OSC do Resolume para enviar ao IP `127.0.0.1`, porta UDP `7001`.
6. Dispare e pare alguns clips e confira `ActiveGlow-OSC.log`, criado na pasta de execução.

Se o Firewall do Windows perguntar, permita comunicação em rede privada.

## Compilação
C++17 / Win32, compilado pelo GitHub Actions com MSVC x64.
