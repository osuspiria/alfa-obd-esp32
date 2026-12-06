# alfa-obd-esp32

Protótipo da **verificação pré-partida** do Alfa 159 1.9 JTDM: um ESP32 liga-se por Bluetooth ao adaptador **Vgate vLinker MS (CV305)**, fala com a centralina Bosch EDC16 e diz se está tudo OK antes de arrancar — como a checklist de um avião.

```
centralina EDC16 ──CAN── vLinker MS ──Bluetooth SPP── ESP32 ──USB── portátil (porta série)
```

Nesta fase o resultado sai na porta série. Ecrã redondo, animações e xadrez do dia vêm depois.

## O que verifica

| Quando | Teste | Como | OK / aviso / falha |
|---|---|---|---|
| Ignição ligada | Bateria | `ATRV` (tensão lida pelo adaptador) | ≥ 12,4 V / ≥ 12,0 V / abaixo |
| Ignição ligada | Códigos de avaria | `0101` (luz de avaria) + `03` | sem códigos / luz acesa sem códigos / com códigos |
| Motor a trabalhar | Tensão de carga | `ATRV` | 13,5–14,8 V / acima / abaixo |
| Motor a trabalhar | Pressão do rail | `0123` (PID OBD padrão) | ≥ 200 bar ao ralenti / abaixo |

**Só lê.** Usa apenas o modo 01, o modo 03 e comandos AT. Nunca envia `04` (apagar erros) nem pedidos de escrita ou ativação.

**Pressão do rail — duas incertezas:**
- O limite de 200 bar é **provisório**. Confirmar no AlfaOBD com o motor quente ao ralenti e ajustar `RAIL_MIN_IDLE_BAR` em `include/config.h`.
- A EDC16 pode não suportar o PID 23 padrão. O programa verifica isso (`0120`) e, se não for suportado, marca **N/D** em vez de inventar um valor. Aí o pedido certo vem da captura do AlfaOBD (guia no Notion).

## Material
- ESP32 **clássico** (WROOM-32, "ESP32 DevKit"). S3, C3 e Pico não têm Bluetooth clássico — o programa nem compila para eles.
- vLinker MS na tomada OBD.
- Cabo USB **de dados**.

## Antes do primeiro teste
1. Confirmar com o telemóvel (app de terminal Bluetooth) que o vLinker liga em **Bluetooth clássico (SPP)**. Se só aparecer em BLE, este código não serve tal como está (ver "Próximos passos").
2. Ver o nome Bluetooth exato do adaptador e o PIN (normalmente `1234`). Pôr em `include/config.h`. Mais fiável: pôr o MAC em `ADAPTER_MAC`.

## Compilar e enviar (PlatformIO)
```bash
pio run -e esp32 -t upload
pio device monitor
```
No VS Code: extensão PlatformIO → *Upload* e depois *Monitor*.

## No carro
1. vLinker na tomada OBD, ESP32 ligado ao portátil por USB, monitor série aberto.
2. **Ignição ligada, motor parado.** Carregar no botão EN/RST do ESP32.
3. Correm os testes de ignição. Depois aparece *"Arranca o motor"*: arrancar (há 90 s).
4. Com o motor a trabalhar correm os outros dois testes e aparece o resumo.
5. A seguir fica em modo monitor: rotações e tensão a cada 2 s.

Todos os comandos enviados e as respostas aparecem no log (`> 010C | 41 0C 0B B8`), para se perceber o que falhou.

## Testes (sem carro)
- `pio test -e native` — testa a interpretação das respostas (tensão, rotações, pressão, PIDs suportados, luz de avaria, códigos P/C/B/U, cabeçalhos CAN, `SEARCHING...`, `NO DATA`).
- O fluxo completo foi também corrido num simulador do vLinker (respostas típicas de um 1.9 JTDM, com P0401 e bateria fraca). **Ainda não foi testado num ESP32 real nem no carro.**

## Ficheiros
```
include/config.h      tudo o que se ajusta: nome/MAC/PIN, protocolo, limites
src/main.cpp          ligação, verificações, resumo, modo monitor
src/elm.cpp/.h        conversa em texto com o ELM327 (envia comando, lê até '>')
src/obd_parse.cpp/.h  interpretação das respostas (sem Arduino, testável no PC)
test/native/          testes da interpretação
```

## Próximos passos
- [ ] Testar no carro e ajustar `RAIL_MIN_IDLE_BAR`.
- [ ] Se o vLinker for só BLE: cliente BLE (NimBLE) com os UUIDs do adaptador (ver com a app nRF Connect).
- [ ] Pedidos Bosch da captura do AlfaOBD: EGR, filtro de partículas, rail (se o PID 23 não existir).
- [ ] Ecrã pequeno que já existe, depois o ecrã redondo.
