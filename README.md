# Projeto: Tranca Inteligente

Integração entre ESP32 e Interface Web via Protocolo MQTT

Integrantes:
- Guilherme Leiser Aquino
- Henry Bissoli Camacho
- Igor Corpolato Fabiano
- Luís Otávio Schroh Cardoso
- Rafael Lucas Rodrigues Sebastião
- Sthefany Beatriz dos Santos Arceles

## Resumo

Este documento descreve a implementação e os testes da etapa de comunicação do projeto Tranca Inteligente. O trabalho consiste na integração entre uma página HTML e um microcontrolador ESP32 por meio do protocolo MQTT, permitindo acompanhar em tempo real o estado da tranca eletrônica e alterar a senha numérica de 4 dígitos diretamente pela web.

Foram utilizados três tópicos principais: tranca/status para indicar se a porta está ABERTA ou FECHADA, tranca/evento para registrar ocorrências (ACESSO_LIBERADO, ACESSO_NEGADO, SENHA_ALTERADA e SENHA_INVALIDA) e tranca/senha/nova para enviar a nova senha ao ESP32.

No microcontrolador, a senha recebida passa por verificação de 4 dígitos e é gravada na memória interna para não se perder caso o dispositivo seja desligado. Os testes feitos com o MQTT Explorer e com a página HTML validaram o envio, o recebimento e o registro de todos os eventos previstos.

## 1. Introdução

Sistemas de controle de acesso baseados em microcontroladores ganham mais flexibilidade quando são conectados a uma rede para monitoramento e configuração remota. Em vez de exigir alteração direta no código do microcontrolador sempre que uma senha precisa ser trocada, a comunicação via rede permite que o usuário gerencie a tranca a partir de um navegador.

Nesta etapa do projeto, integramos a página HTML com o ESP32 usando o protocolo MQTT. O foco foi manter o monitoramento dos eventos de abertura e fechamento que já funcionavam e adicionar o recurso de troca de senha pela web com gravação na memória interna do ESP32.

## 2. Descrição do projeto

O sistema é formado por um módulo com ESP32 responsável pelo controle da tranca eletrônica e pela leitura da senha digitada no teclado local, conectado a uma página HTML que exibe o histórico de uso e oferece uma tela para redefinição de senha.

Monitoramento em tempo real: toda vez que a tranca muda de estado ou alguém tenta digitar uma senha no teclado, o ESP32 publica mensagens nos tópicos tranca/status e tranca/evento. A página HTML recebe essas mensagens e mostra cada registro na tela de histórico com o horário em que ocorreu.

Troca de senha pela web: na tela de configuração, o usuário digita uma nova senha e clica no botão "Trocar senha". A página envia esse texto para o tópico tranca/senha/nova. O ESP32 lê a mensagem, confere se ela possui exatamente 4 dígitos, atualiza a senha do teclado, salva na memória interna para manter após desligamentos e publica a confirmação em tranca/evento.

## 3. Arquitetura geral

O sistema usa o modelo publicação/assinatura (Publish/Subscribe) do MQTT. O ESP32 e a página HTML não se comunicam diretamente um com o outro; ambos se conectam a um Broker MQTT central que encaminha as mensagens conforme os tópicos assinados.

- Módulo da Tranca (ESP32 + teclado + fechadura): valida senhas digitadas localmente, aciona a tranca, salva a senha na memória interna e envia/recebe mensagens MQTT.
- Broker MQTT (TCP e WebSockets): recebe as publicações dos clientes e distribui para quem está inscrito nos tópicos tranca/*.
- Interface Web (página HTML + cliente MQTT JS): exibe a tela de login/troca de senha e a tela com o histórico de status e eventos da tranca.
- Ferramenta de teste (MQTT Explorer): usado nos testes para acompanhar os tópicos em tempo real e simular publicações.

## 4. Protocolos utilizados

- Wi-Fi (IEEE 802.11): faz a ligação sem fio entre o ESP32 e o roteador da rede local.
- TCP/IP: responsável pelo endereçamento na rede e pelo transporte confiável dos dados entre os dispositivos e o broker.
- MQTT: protocolo principal usado pelo ESP32 para publicar o estado da tranca e escutar comandos de troca de senha com baixo consumo de banda.
- MQTT sobre WebSockets: permite que a página HTML aberta no navegador se conecte diretamente ao broker MQTT para enviar a nova senha e atualizar o histórico sem precisar recarregar a página.

### Tópicos MQTT

- tranca/status (ESP32 → HTML): ABERTA ou FECHADA. Mostra se a tranca está aberta ou fechada no momento.
- tranca/evento (ESP32 → HTML): ACESSO_LIBERADO, ACESSO_NEGADO, SENHA_ALTERADA ou SENHA_INVALIDA. Registra tentativas de acesso e o retorno da tentativa de troca de senha.
- tranca/senha/nova (HTML → ESP32): texto com 4 dígitos (ex.: 1234). Tópico novo criado para mandar a nova senha digitada na página HTML para o ESP32.

## 5. Topologia de rede

A rede do projeto segue uma topologia em estrela, onde o roteador Wi-Fi e o Broker MQTT ficam no centro e todos os dispositivos (ESP32, computador com a página HTML e o cliente MQTT Explorer) se conectam a esse ponto central.

Nessa organização, se um cliente web for fechado ou aberto em outro dispositivo, o funcionamento do ESP32 não é afetado, pois ele depende apenas da conexão com o broker.

## 6. Implementação do firmware

No firmware do ESP32, a lógica de controle foi dividida entre a leitura do teclado local, o acionamento da tranca e o tratamento das mensagens MQTT.

Assim que o ESP32 é ligado, ele lê a senha salva na memória interna (usando a biblioteca Preferences da memória flash NVS), conecta-se ao Wi-Fi e faz a inscrição no tópico tranca/senha/nova.

Quando chega uma mensagem nesse tópico, a função de callback executa os seguintes passos:

1. Lê o texto recebido e remove espaços extras nas pontas.
2. Verifica se o texto tem exatamente 4 dígitos numéricos.
3. Se a senha for válida: substitui a senha usada pelo teclado, grava o novo valor na memória interna para não perder quando o ESP32 for desligado e publica SENHA_ALTERADA no tópico tranca/evento.
4. Se não tiver 4 dígitos: mantém a senha antiga e publica SENHA_INVALIDA no tópico tranca/evento para que a página avise o usuário.

O código está em firmware/tranca.ino. Antes de usar, trocar SEU_WIFI e SUA_SENHA pelos dados da sua rede.

## 7. Interface de monitoramento

A interface web foi montada com um menu lateral simples e duas telas principais:

Tela de login e troca de senha: contém os campos de identificação do usuário (nome, email e senha de acesso) na coluna esquerda e, na área principal, o campo para digitar a senha da tranca junto com o botão "Trocar senha". Assim que o botão é clicado, a página publica a senha no MQTT e exibe o aviso "Pedido enviado. Aguardando o ESP32...".

Tela de histórico (Status da tranca): lista os eventos recebidos pelos tópicos tranca/status e tranca/evento com a hora exata de cada registro, mostrando mensagens como "Acesso negado", "Acesso liberado", "Porta foi destrancada" e "Porta foi trancada".

O código da página está em web/index.html.

## 8. Testes realizados

Os testes foram realizados utilizando a página HTML junto com o programa MQTT Explorer para conferir cada mensagem enviada e recebida nos tópicos do sistema.

1. Abertura e fechamento da tranca (tranca/status, ABERTA / FECHADA): a página HTML recebeu os status e registrou no histórico "Porta foi destrancada" (21:06) e "Porta foi trancada" (21:06).
2. Tentativas de acesso com senha certa e errada (tranca/evento, ACESSO_LIBERADO / ACESSO_NEGADO): os eventos apareceram no MQTT Explorer e foram registrados na página como "Acesso liberado" e "Acesso negado" (21:09).
3. Clique no botão "Trocar senha" com 4 dígitos (1234): a página publicou a nova senha corretamente, o ESP32 salvou na memória interna e respondeu com SENHA_ALTERADA.
4. Envio de senha fora do padrão de 4 dígitos: o ESP32 recusou a troca, manteve a senha anterior e publicou SENHA_INVALIDA em tranca/evento.
5. Desligar e religar o ESP32 após alterar a senha: a nova senha continuou funcionando no teclado mesmo após cortar a alimentação do ESP32.

## Conclusão

Com os testes realizados, confirmou-se que a integração entre a página HTML e o ESP32 via MQTT está funcionando conforme o planejado. O monitoramento de status e eventos ocorre em tempo real e a troca remota de senha atualiza o microcontrolador de forma persistente.
