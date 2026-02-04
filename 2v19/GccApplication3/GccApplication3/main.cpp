#define F_CPU 1000000UL
#define MAX_VALUE 111
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>



// 7-сегментные коды для общего анода (пробуйте разные варианты)
const uint8_t seg_codes[12] = {
	0xC0, // 0 - abcdef
	0xF9, // 1 - bc
	0xA4, // 2 - abdeg
	0xB0, // 3 - abcdg
	0x99, // 4 - bcfg
	0x92, // 5 - acdfg
	0x82, // 6 - acdefg
	0xF8, // 7 - abc
	0x80, // 8 - abcdefg
	0x90, // 9 - abcdfg
	0xBF, // - (только сегмент g)
	0xFF  // пусто
};

// Глобальные переменные
volatile uint8_t current_digit = 0;  // 0=сотни, 1=десятки, 2=единицы
uint8_t digits[3];                   // Буфер для цифр
uint16_t counter = 0;                // Текущее число
uint8_t counting = 1;                // 1=автосчет включен
int8_t direction = 1;                // 1=вперед, -1=назад
uint8_t show_minus = 0;

// Инициализация
void init_all() {
	// PORTD - сегменты индикаторов
	DDRD = 0xFF;
	PORTD = 0xFF;
	
	// PORTB: PB0,PB1,PB2 - аноды, PB4,PB5,PB6 - кнопки
	DDRB = (1 << PB0) | (1 << PB1) | (1 << PB2);
	PORTB |= (1 << PB4) | (1 << PB5) | (1 << PB6);
	
	// Таймер 2 для динамической индикации
	TCCR2 = (1 << WGM21);           // CTC режим
	TCCR2 |= (1 << CS22);           // Предделитель 64
	OCR2 = 128;                     // Частота ~122 Гц
	TIMSK |= (1 << OCIE2);          // Прерывание
}

// Разложить число на цифры
void update_digits(uint16_t num) {
	if (show_minus) {
		digits[0] = 10;  // минус
		digits[1] = 10;  // минус
		digits[2] = 10;  // минус
		} else {
		digits[0] = (num / 100) % 10;  // сотни
		digits[1] = (num / 10) % 10;   // десятки
		digits[2] = num % 10;          // единицы
		
		// Скрыть ведущие нули
		if (digits[0] == 0) {
			digits[0] = 11;  // пусто
			if (digits[1] == 0) {
				digits[1] = 11;  // пусто
			}
		}
	}
}

// Прерывание для динамической индикации - КЛЮЧЕВОЙ МОМЕНТ!
ISR(TIMER2_COMP_vect) {
	// 1. СНАЧАЛА выключить ВСЕ индикаторы
	PORTB |= (1 << PB0) | (1 << PB1) | (1 << PB2);
	
	// 2. Небольшая задержка для полного гашения (ВАЖНО!)
	// Без этого будет "призрачное" изображение
	_delay_us(50);
	
	// 3. Установить сегменты для текущей цифры
	PORTD = seg_codes[digits[current_digit]];
	
	// 4. Включить ТОЛЬКО нужный индикатор
	switch(current_digit) {
		case 0:  // Сотни - первый индикатор (PB0)
		PORTB &= ~(1 << PB0);
		break;
		case 1:  // Десятки - второй индикатор (PB1)
		PORTB &= ~(1 << PB1);
		break;
		case 2:  // Единицы - третий индикатор (PB2)
		PORTB &= ~(1 << PB2);
		break;
	}
	
	// 5. Перейти к следующей цифре
	current_digit++;
	if (current_digit >= 3) {
		current_digit = 0;
	}
}

// Простая обработка кнопок
void check_buttons() {
	// Кнопка REVERS (PB4)
	if (!(PINB & (1 << PB4))) {
		_delay_ms(100);
		if (!(PINB & (1 << PB4))) {
			direction = -direction;
			while (!(PINB & (1 << PB4)));
		}
	}
	
	// Кнопка MODE (PB5) - вкл/выкл автосчет
	if (!(PINB & (1 << PB5))) {
		_delay_ms(100);
		if (!(PINB & (1 << PB5))) {
			counting = !counting;
			while (!(PINB & (1 << PB5)));
		}
	}
	
	// Кнопка COUNT (PB6) - сброс на 0
	if (!(PINB & (1 << PB6))) {
		_delay_ms(100);
		if (!(PINB & (1 << PB6))) {
			counter = 0;
			direction = 1;
			show_minus = 0;
			update_digits(counter);
			while (!(PINB & (1 << PB6)));
		}
	}
}

// Автоматический счет
void auto_count() {
	static uint32_t timer = 0;
	
	if (!counting) return;
	
	timer++;
	if (timer >= 1000) {  // 1 секунда
		timer = 0;
		
		if (direction == 1) {
			// Прямой счет: 0 ? 111
			if (counter < MAX_VALUE) {
				counter++;
				} else {
				counter = 0;
			}
			} else {
			// Обратный счет: 111 ? 0
			if (counter > 0) {
				counter--;
				// При достижении 0 показать минус
				if (counter == 0) {
					show_minus = 1;
				}
				} else {
				counter = MAX_VALUE;
				show_minus = 0;
			}
		}
		
		update_digits(counter);
	}
}

int main() {
	// Инициализация
	init_all();
	
	// Начальное значение
	update_digits(counter);
	
	// Включить прерывания
	sei();
	
	// Главный цикл
	while (1) {
		check_buttons();
		auto_count();
		_delay_ms(1);
	}
	
	return 0;
}