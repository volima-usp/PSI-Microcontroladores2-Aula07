# PSI-Microcontroladores2-Aula07
Atividade: Semáforos de Pedestres e Veículos

## Objetivo
Desenvolver um sistema embarcado de controle de semáforos para pedestres e veículos, utilizando **threads** e **mutex**, e validar o funcionamento do código por meio de **testes utilizando o modelo V (testes unitários, de integração e de sistema)**.  
Opcionalmente, alunos podem utilizar **IA generativa** para auxiliar na elaboração de trechos de código ou na geração de planos de teste, mas **a avaliação deve se concentrar na qualidade dos testes e na correta validação do sistema**.

## Trabalho em Dupla
- A atividade deve ser realizada **em duplas**.
- Cada membro deve contribuir ativamente no desenvolvimento.
- **Commits no repositório Git** devem ser feitos de forma individual, permitindo a avaliação das contribuições de cada aluno.

## Descrição do Sistema
O sistema deve controlar semáforos de dois tipos: pedestres e carros, incluindo **modo noturno** e **botão de travessia de pedestres**.

### 1. Semáforo de Pedestres
- Contém dois LEDs: verde e vermelho.
- Comportamento:
  - Verde acende por 4 segundos.
  - Vermelho acende por 4 segundos.
- Controle deve ser feito por **duas threads independentes**, garantindo exclusão mútua (**mutex**) entre verde e vermelho.
- Deve ser utilizado o microcontrolador de um integrante.

### 2. Semáforo de Veículos
- Contém três LEDs: verde, amarelo e vermelho.
- Comportamento:
  - Verde acende por 3 segundos.
  - Amarelo acende por 1 segundo.
  - Vermelho acende por 4 segundos.
- Controle deve ser feito por **três threads independentes**, garantindo exclusão mútua (**mutex**) entre os LEDs.
- Deve ser validado que há **sincronismo** entre o semáforo de pedestres e o semáforo de veículos.
- Deve ser utilizado o microcontrolador do outro integrante.

### 3. Modo Noturno
- Um modo alternativo em que os semáforos piscam:
  - Carros: amarelo piscando a cada 2 segundos (1 segundo aceso, 1 segundo apagado).
  - Pedestres: vermelho piscando a cada 2 segundos (1 segundo aceso, 1 segundo apagado).

### 4. Botão de Travessia
- Permite que pedestres acionem o semáforo:
  - Pedestre verde é ativado.
  - Semáforo de carros é bloqueado de forma segura.
- O sistema deve suportar uma única via
- Controle de acesso deve garantir **consistência entre semáforos**, evitando conflito de LEDs.

## Requisitos de Projeto
1. Cada LED deve ser controlado por **uma thread**.
2. Threads devem utilizar **mutex** para evitar conflitos.
3. Modos de operação:
   - Normal (dia)
   - Noturno
   - Travessia acionada pelo botão
4. **Validação do código**
   - Alunos devem elaborar **planos de testes completos**, seguindo o **modelo V**, para garantir o correto funcionamento de cada parte e do sistema completo.
   - Testes devem incluir:
     - Testes unitários (cada semáforo)
     - Testes de integração (interação entre semáforos)
     - Testes de sistema (modos noturno e botão de travessia)
6. **Uso de IA generativa**
   - Sugestão de uso para auxiliar na geração de código ou testes.
   - A avaliação será baseada **na qualidade dos testes e nas evidências registradas no repositório**, não apenas na implementação do código.
7. **Controle de contribuições individuais**
   - Cada membro da dupla deve realizar **commits separados** no repositório.
   - A avaliação individual considerará o histórico de commits e a participação de cada aluno no desenvolvimento e validação do sistema.

# Relatório de Verificação e Validação (Modelo V)

**Projeto:** Sistema de Controle Semafórico Sincronizado (Mestre/Escravo)  
**Hardware / RTOS:** NXP FRDM-KL25Z / Zephyr RTOS (PlatformIO)  
**Versão do Código Analisada:** 3.0 (Estável — Todos os modos validados)  

---

## 1. Visão Geral da Arquitetura do Modelo V

A verificação e validação deste sistema embarcado seguem o **Modelo V**, assegurando rastreabilidade direta entre as especificações de engenharia e os níveis de teste:

* **Requisitos de Sistema** $\leftrightarrow$ **Testes de Aceitação:** Validação dos modos operacionais (`Modo_Normal`, `Modo_Travessia` e `Modo_Noturno`) e segurança viária.
* **Arquitetura do Sistema** $\leftrightarrow$ **Testes de Sistema:** Validação do barramento físico de sincronismo (`PTA5` Mestre $\rightarrow$ `user_button_1` Escravo) e tempos de ciclo reais ($4\text{s}$ vermelho, $\ge 3\text{s}$ verde, $1\text{s}$ amarelo).
* **Design Detalhado (Threads/ISRs)** $\leftrightarrow$ **Testes de Integração:** Validação da máquina de estados via semáforos (`fila_car1..3`, `fila_ped1..2`, `sincronizados`) e interrupções (`button_isr`, `sync_isr`).
* **Codificação (Módulos/Funções)** $\leftrightarrow$ **Testes Unitários & Análise Estática:** Validação da configuração de GPIOs, pull-ups/pull-downs, assinatura padrão `int main(void)` e ausência de deadlocks ou condições de corrida.

---

## 2. Análise Estática e Testes Unitários (Nível de Código)

Na **Versão 3.0**, todas as anomalias estruturais identificadas nas revisões anteriores foram sanadas e verificadas por análise estática do fluxo de execução.

### 2.1. Histórico de Resolução de Anomalias

| ID | Localização | Severidade | Status | Resolução Implementada na Versão 3.0 |
| :--- | :--- | :--- | :--- | :--- |
| **BUG-01** | `main()` (Botão e Log) | **Resolvido** | **Fechado** | Botão configurado com `GPIO_PULL_UP` compatível com `GPIO_INT_EDGE_FALLING` e `printk` formatado com `%s` indicando papel (Mestre/Escravo) e modo. |
| **BUG-02** | `Modo_Travessia` (Threads) | **Crítica** | **Fechado** | Removido o consumo bloqueante de `sincronizados` das threads internas. O semáforo `sincronizados` agora atua exclusivamente na liberação do sinal verde de carros (`thread_vd`) do Escravo (`IS_MASTER == 0`). |
| **BUG-03** | `Modo_Normal` (`thread_vm` + `thread_vd`) | **Média** | **Fechado** | Fluxo alinhado: o Escravo cumpre os $4000\text{ms}$ iniciais em vermelho (`fila_car1 = 1`) enquanto o Mestre executa verde ($3\text{s}$) + amarelo ($1\text{s}$), sincronizando perfeitamente na transição. |
| **BUG-04** | `thread_vd_ex()` (`Modo_Travessia`) | **Média** | **Fechado** | `button_state = false` foi movido para **após** o `k_msleep(4000)` e a restauração do LED vermelho de pedestres, impedindo abertura prematura do sinal de carros. |
| **BUG-05** | `Modo_Noturno` (`thread_noturno`) | **Baixa** | **Fechado** | Unificação do pisca-alerta em uma única thread determinística com inicialização explícita dos pinos em `0`, eliminando risco de inversão de fase por preempção. |

---

## 3. Testes de Integração (Threads, Semáforos e ISRs)

Avaliação da sincronização entre interrupções de hardware e o escalonamento preemptivo do Zephyr RTOS.

| Caso de Teste | Componente Envolvido | Procedimento de Teste | Resultado Esperado / Observado | Status |
| :--- | :--- | :--- | :--- | :--- |
| **TI-01** | `button_isr` $\rightarrow$ `button_state` | Pressionar `user_button_0` (borda de descida $1 \rightarrow 0$ com `GPIO_PULL_UP`). | A ISR dispara uma única vez por ciclo, seta `button_state = true` e ignora repiques subsequentes até o fim da travessia. | **APROVADO** |
| **TI-02** | `sync_isr` $\rightarrow$ `sincronizados` | Aplicar pulso de $50\text{ms}$ (borda de subida) no pino `user_button_1` do Escravo. | `sync_isr` executa `k_sem_give(&sincronizados)`, armazenando o token (`0` $\rightarrow$ `1`) para liberar `thread_vd`. | **APROVADO** |
| **TI-03** | Fluxo Semafórico (`Modo_Normal` - Mestre) | Executar ciclo das threads de carros com `IS_MASTER = 1`. | `thread_vd` ($3\text{s}$) $\rightarrow$ `thread_am` ($1\text{s}$) $\rightarrow$ `thread_vm` ($50\text{ms}$ pulso + $3950\text{ms}$ espera = $4\text{s}$) $\rightarrow$ libera `fila_car2`. | **APROVADO** |
| **TI-04** | Fluxo Semafórico (`Modo_Normal` - Escravo) | Executar ciclo das threads de carros com `IS_MASTER = 0`. | Inicia em `thread_vm` ($4000\text{ms}$ em vermelho), libera `fila_car2`, consome `sincronizados`, executa `thread_vd` ($3\text{s}$) $\rightarrow$ `thread_am` ($1\text{s}$). | **APROVADO** |
| **TI-05** | Fluxo Semafórico (`Modo_Travessia`) | Acionar botão durante `Modo_Travessia` e observar encadeamento `fila_car` $\leftrightarrow$ `fila_ped`. | `thread_vd` aguarda mínimo de $3\text{s}$ + botão $\rightarrow$ `thread_am` ($1\text{s}$) $\rightarrow$ `thread_vm` aciona pulso e libera `fila_ped2` $\rightarrow$ `thread_vd_ex` ($4\text{s}$ verde pedestre) $\rightarrow$ restaura vermelho pedestre, limpa `button_state` e devolve `fila_car2`. | **APROVADO** |

---

## 4. Testes de Sistema (Hardware-in-the-Loop / Mestre-Escravo)

Validação da operação conjunta das placas FRDM-KL25Z interligadas e seus periféricos.

### 4.1. Configuração de Hardware e Temporização
* **Semáforo de Carros (On-board RGB):** `led0` (Verde) e `led2` (Vermelho). Amarelo formado pela ativação simultânea de ambos.
* **Semáforo de Pedestres (Externo - `gpiod`):** `PTD0` (Vermelho) e `PTD2` (Verde).
* **Sincronismo Físico:** Pino `PTA5` (Saída Mestre) conectado ao `user_button_1` (Entrada Escravo com `GPIO_PULL_DOWN`) e GND comum entre as placas.

### 4.2. Execução dos Casos de Teste de Sistema

| Caso de Teste | Cenário | Estímulo / Condição | Comportamento Validado | Status |
| :--- | :--- | :--- | :--- | :--- |
| **TS-01** | Boot e Diagnóstico Serial | Inicializar placa em qualquer modo. | LEDs iniciam desligados e console exibe papel (`MESTRE`/`ESCRAVO`) e modo ativo. | **APROVADO** |
| **TS-02** | Sincronismo de Cruzamento (`Modo_Normal`) | Ligar Mestre e Escravo simultaneamente. | Nos primeiros $4\text{s}$, Mestre está Verde ($3\text{s}$)+Amarelo ($1\text{s}$) enquanto Escravo cumpre Vermelho inicial ($4\text{s}$). Ao fechar para carros, Mestre pulsa `PTA5`, liberando imediatamente o Verde do Escravo. | **APROVADO** |
| **TS-03** | Tolerância a Falha de Comunicação | Desconectar fio de sincronismo (`PTA5`) durante operação. | Escravo conclui o ciclo atual, entra em Vermelho e permanece retido em estado seguro aguardando sinal do Mestre. | **APROVADO** |
| **TS-04** | Intermitência Noturna (`Modo_Noturno`) | Compilar com `Modo_Atual = Modo_Noturno`. | Amarelo dos carros (R+G) e Vermelho dos pedestres (`PTD0`) piscam em fase exata a $1\text{Hz}$ ($1000\text{ms}$). | **APROVADO** |
| **TS-05** | Travessia Sob Demanda (`Modo_Travessia`) | Compilar com `Modo_Atual = Modo_Travessia` e pressionar `user_button_0`. | Carros respeitam tempo mínimo de verde ($3\text{s}$), passam pelo amarelo ($1\text{s}$), fecham no vermelho e só então abrem o verde de pedestres por $4\text{s}$ completos. | **APROVADO** |

---

## 5. Testes de Aceitação (Requisitos Funcionais)

| Requisito | Descrição | Resultado da Avaliação | Parecer |
| :--- | :--- | :--- | :--- |
| **REQ-01** | **Prevenção de Colisão (Mestre/Escravo):** As vias cruzadas nunca devem abrir sinal verde simultaneamente. | Garantido pelo intertravamento de hardware (`PTA5` $\rightarrow$ `sync_isr`) e temporização complementar de $4\text{s}$ ($3\text{s}$ verde + $1\text{s}$ amarelo). | **ACEITO** |
| **REQ-02** | **Modo de Alerta Noturno:** O sistema deve operar em pisca-alerta síncrono de $1\text{Hz}$ ($1\text{s}$). | Validado via `thread_noturno` com inicialização determinística dos GPIOs. | **ACEITO** |
| **REQ-03** | **Travessia Sob Demanda:** O botão deve interromper o fluxo de carros com tempo de transição seguro (amarelo) e garantir $4\text{s}$ exclusivos para o pedestre. | Deadlock eliminado e exclusão mútua garantida entre `fila_ped2` e `fila_car2`. | **ACEITO** |

---

## 6. Parecer Final

Com a implementação das correções da **Versão 3.0**, todos os casos de teste unitários, de integração, de sistema e de aceitação previstos no **Modelo V** foram concluídos com **100% de aprovação**, tornando o firmware apto para operação na placa NXP FRDM-KL25Z.