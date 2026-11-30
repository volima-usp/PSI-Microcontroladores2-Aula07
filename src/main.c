#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>

//=======================================================
// Define se o modo da placa é mestre (1) ou escravo (0)
//=======================================================
#define IS_MASTER 0

//=======================================================
// LEDS EXTERNOS - Semáforo de pedestres (Port D)
//=======================================================
static const struct device *port_d = DEVICE_DT_GET(DT_NODELABEL(gpiod));
#define led_vd 2    // pino PTD2 como pino do LED verde externo
#define led_vm 0    // pino PTD0 como pino do LED vermelho externo

//=======================================================
// LEDS DA PLACA - Semáforo de carros
//=======================================================
#define LED_red DT_ALIAS(led2)
#define LED_green DT_ALIAS(led0)

#if DT_NODE_HAS_STATUS(LED_green, okay)
static const struct gpio_dt_spec led_gr = GPIO_DT_SPEC_GET(LED_green, gpios);
#else
#error "Unsupported board: led0 devicetree alias is not defined"
#endif 

#if DT_NODE_HAS_STATUS(LED_red, okay)
static const struct gpio_dt_spec led_rd = GPIO_DT_SPEC_GET(LED_red, gpios);
#else
#error "Unsupported board: led2 devicetree alias is not defined"
#endif 

//=======================================================
// Configuração do botão de pedestres
//=======================================================
#define BUTTON_NODE DT_NODELABEL(user_button_0)

#if DT_NODE_HAS_STATUS(BUTTON_NODE, okay)
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);
#else
#error "Unsupported board: user_button_0 devicetree alias is not defined"
#endif 

static struct gpio_callback button_cb_data;
volatile bool button_state = false;

void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    if (!button_state) {
        button_state = true;
        printk("\n=== BOTÃO PRESSIONADO: PEDESTRE SOLICITOU TRAVESSIA ===\n");
    }
}

//=======================================================
// Configuração de pino e semáforo de sincronização
//=======================================================
K_SEM_DEFINE(sincronizados, 0, 1);

#if IS_MASTER == 0
    #define SYNC_NODE DT_NODELABEL(user_button_1)
    #if DT_NODE_HAS_STATUS(SYNC_NODE, okay)
    static const struct gpio_dt_spec sync = GPIO_DT_SPEC_GET(SYNC_NODE, gpios);
    #else
    #error "Unsupported board: user_button_1 devicetree alias is not defined"
    #endif 
    static struct gpio_callback sync_cb_data;

    void sync_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
    {
        printk("\n=== Sincronização Recebida: Mestre ficou vermelho, liberando Escravo ===\n");
        k_sem_give(&sincronizados); 
    }
#else
    static const struct device *port_a = DEVICE_DT_GET(DT_NODELABEL(gpioa));
    #define sync_pin 5 // pino PTA5 para disparo do sinal de sincronização
#endif

//=======================================================
// Modo de trabalho do código
//=======================================================
#define Modo_Normal 0
#define Modo_Travessia 1
#define Modo_Noturno 2
#define Modo_Atual Modo_Travessia

//=======================================================
// Semáforos para controle de estado (Pedestres e Carros)
//=======================================================
K_SEM_DEFINE(fila_ped1, 1, 1); // Pedestre Vermelho (inicia ativo)
K_SEM_DEFINE(fila_ped2, 0, 1); // Pedestre Verde

#if IS_MASTER == 1
    #define INIT_CAR_RED 0
    #define INIT_CAR_GREEN 1
#else
    #define INIT_CAR_RED 1
    #define INIT_CAR_GREEN 0
#endif

K_SEM_DEFINE(fila_car1, INIT_CAR_RED, 1);   // Carro Vermelho
K_SEM_DEFINE(fila_car2, INIT_CAR_GREEN, 1); // Carro Verde
K_SEM_DEFINE(fila_car3, 0, 1);              // Carro Amarelo

//=======================================================
// IMPLEMENTAÇÃO DOS MODOS DE OPERAÇÃO
//=======================================================

#if Modo_Atual == Modo_Travessia
    const char *modo = "Travessia (Pedestre sob demanda)";

    void thread_vm_ex(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_ped1, K_FOREVER);
            gpio_pin_set(port_d, led_vm, 1);   
            gpio_pin_set(port_d, led_vd, 0);
            k_msleep(50);
            // Mantém vermelho aceso até que fila_ped2 seja liberado pelo sinal vermelho de carros
            k_sem_give(&fila_ped1);
        } 
    }

    void thread_vd_ex(void *p1, void *p2, void *p3) {
        while (1) {
            // Aguarda a thread de carro vermelho liberar a travessia segura
            k_sem_take(&fila_ped2, K_FOREVER);
            k_sem_take(&fila_ped1, K_FOREVER); // Assume exclusividade dos LEDs de pedestre

            gpio_pin_set(port_d, led_vm, 0);
            gpio_pin_set(port_d, led_vd, 1);
            printk("\n[PEDESTRE] Travessia liberada por 4 segundos!\n");
            
            k_msleep(4000); // Tempo seguro de travessia

            // Retorna pedestre para vermelho ANTES de limpar button_state
            gpio_pin_set(port_d, led_vd, 0);
            gpio_pin_set(port_d, led_vm, 1);
            button_state = false; 

            k_sem_give(&fila_ped1); // Devolve controle ao estado vermelho padrão
            k_sem_give(&fila_car2); // Libera o ciclo dos carros para voltar ao verde
        }     
    }

    void thread_vd(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car2, K_FOREVER);
            
            #if IS_MASTER == 0
                // Escravo aguarda pulso do Mestre antes de abrir o verde
                k_sem_take(&sincronizados, K_FOREVER);
            #endif

            gpio_pin_set_dt(&led_rd, 0);
            gpio_pin_set_dt(&led_gr, 1);

            // Permanece no verde pelo menos 3000ms, ou continuamente se ninguém apertou o botão
            k_msleep(3000);
            while (!button_state) {
                k_msleep(50);
            }

            // Pedestre solicitou travessia: passa para o amarelo
            k_sem_give(&fila_car3);
        } 
    }

    void thread_am(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car3, K_FOREVER);  
            
            gpio_pin_set_dt(&led_rd, 1);
            gpio_pin_set_dt(&led_gr, 1);
            printk("\n[CARROS] Amarelo ativo (1s)...\n");
            k_msleep(1000);

            k_sem_give(&fila_car1);
        } 
    }

    void thread_vm(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car1, K_FOREVER);

            gpio_pin_set_dt(&led_gr, 0);
            gpio_pin_set_dt(&led_rd, 1);

            #if IS_MASTER == 1
                // MESTRE: Envia pulso de sincronização ao fechar para carros
                gpio_pin_set(port_a, sync_pin, 1);
                k_msleep(50);
                gpio_pin_set(port_a, sync_pin, 0);
            #endif

            if (button_state) {
                // Se houve solicitação de pedestre, libera a travessia (que devolverá fila_car2 ao fim)
                k_sem_give(&fila_ped2);
            } else {
                // Ciclo inicial do Escravo sem solicitação de pedestre
                k_msleep(4000);
                k_sem_give(&fila_car2);
            }
        } 
    }

    K_THREAD_DEFINE(greenEx_tid, 512, thread_vd_ex, NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(redEx_tid,   512, thread_vm_ex, NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(green_tid,   512, thread_vd,    NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(yellow_tid,  512, thread_am,    NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(red_tid,     512, thread_vm,    NULL, NULL, NULL, 5, 0, 0);

#elif Modo_Atual == Modo_Noturno
    const char *modo = "Noturno";

    void thread_noturno(void *p1, void *p2, void *p3) {
        // Garante que todos iniciem apagados para piscar em fase exata
        gpio_pin_set_dt(&led_rd, 0);
        gpio_pin_set_dt(&led_gr, 0);
        gpio_pin_set(port_d, led_vm, 0);
        gpio_pin_set(port_d, led_vd, 0);

        while (1) {
            gpio_pin_toggle_dt(&led_rd);
            gpio_pin_toggle_dt(&led_gr);
            gpio_pin_toggle(port_d, led_vm);
            k_msleep(1000);
        }
    }

    K_THREAD_DEFINE(noturno_tid, 512, thread_noturno, NULL, NULL, NULL, 5, 0, 0);

#elif Modo_Atual == Modo_Normal
    const char *modo = "Diurno (Normal)";

    void thread_vd_ex(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_ped1, K_FOREVER);
            gpio_pin_set(port_d, led_vd, 1);
            gpio_pin_set(port_d, led_vm, 0); 
            k_msleep(4000);
            k_sem_give(&fila_ped2); 
        }     
    }

    void thread_vm_ex(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_ped2, K_FOREVER);
            gpio_pin_set(port_d, led_vm, 1);   
            gpio_pin_set(port_d, led_vd, 0);
            k_msleep(4000);
            k_sem_give(&fila_ped1);
        } 
    }

    void thread_vm(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car1, K_FOREVER);

            gpio_pin_set_dt(&led_rd, 1);
            gpio_pin_set_dt(&led_gr, 0);

            #if IS_MASTER == 1
                gpio_pin_set(port_a, sync_pin, 1);
                k_msleep(50);
                gpio_pin_set(port_a, sync_pin, 0);
                k_msleep(3950);
            #else
                k_msleep(4000);
            #endif

            k_sem_give(&fila_car2);
        } 
    }

    void thread_vd(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car2, K_FOREVER);  
            #if IS_MASTER == 0
                k_sem_take(&sincronizados, K_FOREVER);
            #endif              
            
            gpio_pin_set_dt(&led_rd, 0);
            gpio_pin_set_dt(&led_gr, 1);
            k_msleep(3000);

            k_sem_give(&fila_car3);
        } 
    }

    void thread_am(void *p1, void *p2, void *p3) {
        while (1) {
            k_sem_take(&fila_car3, K_FOREVER);  
            gpio_pin_set_dt(&led_rd, 1);
            gpio_pin_set_dt(&led_gr, 1);
            k_msleep(1000);

            k_sem_give(&fila_car1);
        } 
    }

    K_THREAD_DEFINE(greenEx_tid, 512, thread_vd_ex, NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(redEx_tid,   512, thread_vm_ex, NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(green_tid,   512, thread_vd,    NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(red_tid,     512, thread_vm,    NULL, NULL, NULL, 5, 0, 0);
    K_THREAD_DEFINE(yellow_tid,  512, thread_am,    NULL, NULL, NULL, 5, 0, 0);

#else
    const char *modo = "Erro: modo inválido";
#endif

//=======================================================
// Função Principal (Inicialização de Hardware)
//=======================================================
int main(void)
{ 
    int ret_but, ret_led_vd, ret_led_vm, ret_led_ped_vm, ret_led_ped_vd;
    
#if IS_MASTER == 0
    if (!gpio_is_ready_dt(&sync)) {
        printk("ERRO: Pino de sync (Escravo) não está disponível!\n");
        return -1;
    }
    gpio_pin_configure_dt(&sync, GPIO_INPUT | GPIO_PULL_DOWN);
    gpio_pin_interrupt_configure_dt(&sync, GPIO_INT_EDGE_RISING);
    gpio_init_callback(&sync_cb_data, sync_isr, BIT(sync.pin));
    gpio_add_callback(sync.port, &sync_cb_data);
#else
    if (!device_is_ready(port_a)) {
        printk("ERRO: port_a (Mestre) não está pronto!\n");
        return -1;
    }
    gpio_pin_configure(port_a, sync_pin, GPIO_OUTPUT_INACTIVE);
#endif

    if (!gpio_is_ready_dt(&button)) {
        printk("ERRO: Botão não está disponível!\n");
        return -1;
    }
    
    ret_but = gpio_pin_configure_dt(&button, GPIO_INPUT | GPIO_PULL_UP);
    if (ret_but < 0) {
        printk("ERRO: falha ao configurar botão!\n");
        return -1;
    }

    ret_led_vd = gpio_pin_configure_dt(&led_gr, GPIO_OUTPUT_INACTIVE);
    ret_led_vm = gpio_pin_configure_dt(&led_rd, GPIO_OUTPUT_INACTIVE);
    if (ret_led_vd < 0 || ret_led_vm < 0) {
        printk("ERRO: Falha ao configurar GPIOs dos LEDs da placa\n");
        return -1;
    }        

    ret_led_ped_vd = gpio_pin_configure(port_d, led_vd, GPIO_OUTPUT_INACTIVE);
    ret_led_ped_vm = gpio_pin_configure(port_d, led_vm, GPIO_OUTPUT_INACTIVE);
    if (ret_led_ped_vd < 0 || ret_led_ped_vm < 0) {
        printk("ERRO: Falha ao configurar GPIOs dos LEDs externos\n");
        return -1;
    }     

    gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_FALLING);
    gpio_init_callback(&button_cb_data, button_isr, BIT(button.pin));
    gpio_add_callback(button.port, &button_cb_data);

    printk("\nInicializando placa (%s) no modo %s\n", IS_MASTER ? "MESTRE" : "ESCRAVO", modo);
    k_sleep(K_FOREVER);
    return 0;
}