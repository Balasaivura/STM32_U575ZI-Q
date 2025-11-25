/*
 * A600_commads.c
 *
 *  Created on: Nov 18, 2025
 *      Author: aratek
 */

//User Includes
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stm32u5xx_hal.h>

//Private Variables
#define BLOCK_SIZE 16432
uint32_t buffer_offset = 0;

/*int _write(int file, char *ptr, int len)
 {
 UART_HandleTypeDef huart2;
 // Replace '&huart2' with your specific debug UART handle
 HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, HAL_MAX_DELAY);
 return len;
 }*/

/**
 * @brief  Sends a command to the A600 and waits for a response.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  cmd_string:   The AT command to send (must end in \r\n)
 * @param  timeout:      How long to wait for the *first byte* of the response
 * @param  out_response_buffer: Buffer to store the full response
 * @param  buffer_size:  Size of the response buffer
 * @return The 1-byte response code (e.g., 0x00 for success, 0x1C for timeout)
 * Returns 0xFF on a HAL-level timeout (module never replied).
 */
uint8_t A600_Execute_Command(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, char *cmd_string, uint32_t timeout,
		uint8_t *out_response_buffer, uint16_t buffer_size) {
	uint8_t rx_char;
	uint16_t rx_index = 0;
	HAL_StatusTypeDef ret;

	// --- Step 1: Flush any old/junk data from the RX buffer ---
	while (HAL_UART_Receive(huart_module, &rx_char, 1, 1) == HAL_OK)
		;

	// Clear the user's response buffer
	memset(out_response_buffer, 0, buffer_size);

	// --- Step 2: Send the new command ---
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd_string, strlen(cmd_string),
			100);

	// --- Step 3: Wait for the first byte with the specified timeout ---
	ret = HAL_UART_Receive(huart_module, &rx_char, 1, timeout);

	if (ret == HAL_OK) {
		// We got the first byte! Add it to the buffer.
		out_response_buffer[rx_index++] = rx_char;

		// --- Step 4: Loop to get the rest of the message (if any) ---
		// Use a shorter 100ms timeout between subsequent bytes.
		while (rx_index < buffer_size - 1) {
			ret = HAL_UART_Receive(huart_module, &rx_char, 1, 100);
			if (ret == HAL_OK) {
				out_response_buffer[rx_index++] = rx_char;
			} else if (ret == HAL_TIMEOUT) {
				break; // Message is complete
			}
		}

		// Return the first byte, which is always the response code
		return out_response_buffer[0];
	} else {
		// HAL_TIMEOUT, HAL_ERROR, etc.
		// Module failed to send *any* data in time.
		return 0xFF; // 0xFF is our code for "No response"
	}
}

/**
 * @brief  This function gets image size from module.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 **/

void Get_Image_Size(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+GET+IMGSIZE\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		// Calculate width by combining the first two bytes
		int width = (response_buffer[1] << 8) | response_buffer[2];

		// Calculate height by combining the next two bytes
		int height = (response_buffer[3] << 8) | response_buffer[4];
		sprintf(msg, "Module reports Image size is %d width x %d height .\r\n",
				width, height);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to get image size. Error Code: 0x%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief  this function gets the fingerprint status (i.e finger is placed or not.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * */

void Get_Finger_Status(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+PROBE+FIRFINGER+0+25+5\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		uint16_t status1 = (response_buffer[1] << 8) | response_buffer[2];
		uint16_t status2 = (response_buffer[3] << 8) | response_buffer[4];
		uint16_t status3 = (response_buffer[5] << 8) | response_buffer[6];
		sprintf(msg, "Status we get from the Module %d , %d, and %d\r\n",
				status1, status2, status3);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to get Finger status. Error Code 0x%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

uint16_t Get_Packet_Byte_Size(uint8_t code) {
	switch (code) {
	case 1:
		return 1152;
	case 2:
		return 2304; // Recommended for STM32
	case 3:
		return 4608;
	case 4:
		return 9216;
	case 5:
		return 18432;
	case 6:
		return 36864;
	default:
		return 1152;
	}
}
/**
 * @brief  Waits for a finger, captures it, and downloads the RAW image automatically.
 * @param  packet_code: 1 to 6. Use '2' (2304 bytes) for safe memory usage on STM32.
 */
void Get_FIRIMAGE(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t packet_code) {
	char cmd[50];
	char msg[100];
	uint8_t probe_rx_buf[50];

	// 1. Setup Buffer
	// We add +100 bytes of "Safety Padding" to hold the Echo text (AT+GET...)
	// without cutting off the image data at the end.
	uint16_t chunk_size = Get_Packet_Byte_Size(packet_code);
	uint16_t buffer_size = chunk_size + 100;
	static uint8_t chunk_buf[5000];

	if (buffer_size > sizeof(chunk_buf)) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Error: Buffer too small.\r\n", 26, 100);
		return;
	}

	// --- STEP 1: PROBE (Capture) ---
	sprintf(cmd, "AT+PROBE+FIRFINGER+0+25+%d\r\n", packet_code);

	// Flush RX
	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "Place Finger (Waiting 5s)...\r\n", 29, 100);
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Wait for response
	HAL_UART_Receive(huart_module, probe_rx_buf, 50, 6000);

	// Analyze Probe Response
	int idx = -1;
	for (int i = 0; i < 40; i++) {
		if (probe_rx_buf[i] == 0x00) {
			idx = i;
			break;
		}
		if (probe_rx_buf[i] == 0x02) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "No finger.\r\n", 12,
					100);
			return;
		}
	}

	if (idx == -1) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Probe Failed (No 0x00 found).\r\n", 31, 100);
		return;
	}

	// Parse Total Length (3 Bytes)
	uint32_t total_len = probe_rx_buf[idx + 1] | (probe_rx_buf[idx + 2] << 8)
			| ((uint32_t) probe_rx_buf[idx + 3] << 16);

	sprintf(msg, "Capture OK! Total: %lu bytes. Downloading...\r\n", total_len);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// --- STEP 2: DOWNLOAD LOOP ---
	int packet_id = 0;
	uint8_t finished = 0;

	while (!finished) {
		HAL_Delay(50);
		sprintf(cmd, "AT+GET+FIRIMAGE+%d\r\n", packet_id);

		// Flush RX
		while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
			;

		// Clear buffer with 0xFF so we can distinguish data from empty space
		memset(chunk_buf, 0xFF, buffer_size);

		HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

		// RECEIVE WITH EXTRA PADDING
		// We ask for 'chunk_size + 50' to ensure we get the Data AND the Echo.
		// We accept HAL_TIMEOUT because the last packet might be short.
		HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, chunk_buf,
				chunk_size + 50, 3000);

		if (ret == HAL_OK || ret == HAL_TIMEOUT) {
			// --- ECHO SCANNING LOGIC ---
			// The buffer likely contains: "AT+GET+FIRIMAGE+0\r\n" + [0x00] + [DATA]
			// We scan the first 60 bytes to find the status code.

			int status_idx = -1;
			uint8_t status = 0xFF;

			for (int i = 0; i < 60; i++) {
				// Look for Success (0x00) OR EOF (0x30) OR Error (0x01)
				// Note: We ignore 0x41 ('A'), 0x46 ('F'), etc.
				if (chunk_buf[i] == 0x00 || chunk_buf[i] == 0x30
						|| chunk_buf[i] == 0x01) {
					status_idx = i;
					status = chunk_buf[i];
					break;
				}
			}

			if (status_idx != -1) {
				if (status == 0x00) // Success
						{
					// VALID DATA STARTS AT: chunk_buf[status_idx + 1]
					// The length of valid data is 'chunk_size' (or less for last packet)

					sprintf(msg, ">> Packet %d OK (Found at idx %d)\r\n",
							packet_id, status_idx);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);

					packet_id++;
				} else if (status == 0x30) // EOF
						{
					HAL_UART_Transmit(huart_debug,
							(uint8_t*) "Download Complete (0x30).\r\n", 27,
							100);
					finished = 1;
				} else {
					sprintf(msg, "Error Packet %d: 0x%02X\r\n", packet_id,
							status);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);
					finished = 1;
				}
			} else {
				// If we scanned 60 bytes and found NO status code
				HAL_UART_Transmit(huart_debug,
						(uint8_t*) "Error: Could not find Status Byte (0x00) in Echo.\r\n",
						51, 100);

				// Debug: Print first 10 bytes to see what garbage we got
				for (int d = 0; d < 10; d++) {
					sprintf(msg, "%02X ", chunk_buf[d]);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, 3, 50);
				}
				HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 50);
				finished = 1;
			}
		} else {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "Critical HAL Error.\r\n",
					21, 100);
			finished = 1;
		}
	}
}

/**
 * @brief  Captures and Downloads a JPEG Compressed Fingerprint Image.
 * @param  packet_code: Use '2' (2304 bytes) for efficient, safe downloading.
 */
void Capture_And_Download_JPEG(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t packet_code) {
	char cmd[50];
	char msg[100];
	uint8_t probe_rx_buf[50];

	// Setup Buffer (Chunk Size + 100 bytes for Echo/Padding)
	uint16_t chunk_size = Get_Packet_Byte_Size(packet_code);
	uint16_t buffer_size = chunk_size + 100;
	static uint8_t chunk_buf[5000];

	// --- STEP 1: PROBE JPEG (Capture) ---
	// Command: AT+PROBE+JPEGFINGER + Mode(0) + Timeout(25=5s) + PacketCode
	sprintf(cmd, "AT+PROBE+JPEGFINGER+0+25+%d\r\n", packet_code); //

	// Flush RX
	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "Place Finger (Waiting 5s for JPEG)...\r\n", 39, 100);
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Wait for response (Timeout > 5s)
	HAL_UART_Receive(huart_module, probe_rx_buf, 50, 6000);

	// Analyze Probe Response
	int idx = -1;
	for (int i = 0; i < 40; i++) {
		if (probe_rx_buf[i] == 0x00) {
			idx = i;
			break;
		} // Success [cite: 183]
		if (probe_rx_buf[i] == 0x02) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "No finger.\r\n", 12,
					100);
			return;
		}
		if (probe_rx_buf[i] == 0x1C) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "Timeout.\r\n", 10, 100);
			return;
		}
	}

	if (idx == -1) {
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Probe Failed.\r\n", 15, 100);
		return;
	}

	// CALCULATE TOTAL SIZE (Using Little-Endian based on your previous logs)
	// Packet is: [Status] [LenLow] [LenMid] [LenHigh]
	uint32_t total_len = probe_rx_buf[idx + 1] | (probe_rx_buf[idx + 2] << 8)
			| ((uint32_t) probe_rx_buf[idx + 3] << 16);

	sprintf(msg, "JPEG Capture OK! Size: %lu bytes. Downloading...\r\n",
			total_len);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// --- STEP 2: DOWNLOAD LOOP ---
	int packet_id = 0;
	uint8_t finished = 0;
	int retry_count = 0;

	while (!finished) {
		HAL_Delay(50); // Important Delay

		// Command: AT+GET+JPEGIMAGE + PacketID [cite: 197]
		sprintf(cmd, "AT+GET+JPEGIMAGE+%d\r\n", packet_id);

		// Flush RX
		while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
			;

		memset(chunk_buf, 0xFF, buffer_size);

		HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

		// Receive with Padding for Echoes
		HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, chunk_buf,
				chunk_size + 60, 3000);

		if (ret == HAL_OK || ret == HAL_TIMEOUT) {
			// Scan for Status Code
			int status_idx = -1;
			uint8_t status = 0xFF;

			for (int i = 0; i < 80; i++) {
				if (chunk_buf[i] == 0x00 || chunk_buf[i] == 0x30
						|| chunk_buf[i] == 0x01) {
					status_idx = i;
					status = chunk_buf[i];
					break;
				}
			}

			if (status_idx != -1) {
				if (status == 0x00) // Success
						{
					sprintf(msg, ">> Pkt %d OK (Idx %d)\r\n", packet_id,
							status_idx);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);

					// SAVE DATA: Valid JPEG bytes are at &chunk_buf[status_idx + 1]

					packet_id++;
					retry_count = 0;
				} else if (status == 0x30) // EOF [cite: 205]
						{
					HAL_UART_Transmit(huart_debug,
							(uint8_t*) "JPEG Download Complete (0x30).\r\n", 32,
							100);
					finished = 1;
				} else {
					sprintf(msg, "Error Pkt %d: 0x%02X\r\n", packet_id, status);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);
					finished = 1;
				}
			} else {
				// Retry Logic
				if (retry_count < 3) {
					sprintf(msg, "Retry Pkt %d (Att %d)...\r\n", packet_id,
							retry_count + 1);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);
					retry_count++;
				} else {
					HAL_UART_Transmit(huart_debug,
							(uint8_t*) "Failed after retries.\r\n", 23, 100);
					finished = 1;
				}
			}
		}
	}
}

/**
 * @brief  Captures a finger and downloads the RAW IMAGE (AT+GET+IMAGE).
 * @param  packet_code: Use '2' (2304 bytes) for safe STM32 usage.
 */
void Capture_And_Get_Raw_Image(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t packet_code) {
	char cmd[50];
	char msg[100];
	uint8_t probe_rx_buf[50];

	// 1. Setup Buffer
	// We add 100 bytes for Echo/Padding safety
	uint16_t chunk_size = Get_Packet_Byte_Size(packet_code);
	uint16_t buffer_size = chunk_size + 100;
	static uint8_t chunk_buf[5000];

	// --- STEP 1: PROBE (Capture) ---
	// We use PROBE+FIRFINGER to ensure the raw buffer is populated.
	// (You could also use JPEGFINGER, but FIRFINGER is cleaner for raw data).
	sprintf(cmd, "AT+PROBE+JPEGFINGER+0+25+%d\r\n", packet_code);

	// Flush RX
	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "Place Finger (Waiting 5s)...\r\n", 29, 100);
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Wait for response
	HAL_UART_Receive(huart_module, probe_rx_buf, 50, 6000);

	// Analyze Probe Response
	int idx = -1;
	for (int i = 0; i < 40; i++) {
		if (probe_rx_buf[i] == 0x00) {
			idx = i;
			break;
		}
		if (probe_rx_buf[i] == 0x02) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "No finger.\r\n", 12,
					100);
			return;
		}
		if (probe_rx_buf[i] == 0x1C) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "Timeout.\r\n", 10, 100);
			return;
		}
	}

	if (idx == -1) {
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Probe Failed.\r\n", 15, 100);
		return;
	}

	// Parse Total Length (Little-Endian)
	uint32_t total_len = probe_rx_buf[idx + 1] | (probe_rx_buf[idx + 2] << 8)
			| ((uint32_t) probe_rx_buf[idx + 3] << 16);

	sprintf(msg,
			"Capture OK! Size: %lu bytes. Downloading (AT+GET+IMAGE)...\r\n",
			total_len);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// --- STEP 2: DOWNLOAD LOOP ---
	int packet_id = 0;
	uint8_t finished = 0;
	int retry_count = 0;

	while (!finished) {
		HAL_Delay(50); // Critical Delay

		// --- COMMAND CHANGE HERE ---
		// We use "AT+GET+IMAGE" instead of "AT+GET+FIRIMAGE"
		sprintf(cmd, "AT+GET+IMAGE+%d\r\n", packet_id);

		// Flush RX
		while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
			;

		memset(chunk_buf, 0xFF, buffer_size);

		HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

		// Receive with Timeout (Partial packet support)
		HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, chunk_buf,
				chunk_size + 60, 3000);

		if (ret == HAL_OK || ret == HAL_TIMEOUT) {
			// Scan for Status Code (0x00, 0x30, 0x01)
			int status_idx = -1;
			uint8_t status = 0xFF;

			for (int i = 0; i < 80; i++) {
				if (chunk_buf[i] == 0x00 || chunk_buf[i] == 0x30
						|| chunk_buf[i] == 0x01) {
					status_idx = i;
					status = chunk_buf[i];
					break;
				}
			}

			if (status_idx != -1) {
				if (status == 0x00) // Success
						{
					sprintf(msg, ">> Packet %d OK (Idx %d)\r\n", packet_id,
							status_idx);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);

					// VALID DATA: &chunk_buf[status_idx + 1]
					// (Store this to SD Card)

					packet_id++;
					retry_count = 0;
				} else if (status == 0x30) // EOF
						{
					HAL_UART_Transmit(huart_debug,
							(uint8_t*) "Raw Image Download Complete (0x30).\r\n",
							37, 100);
					finished = 1;
				} else {
					sprintf(msg, "Error Pkt %d: 0x%02X\r\n", packet_id, status);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);
					finished = 1;
				}
			} else {
				// Retry Logic
				if (retry_count < 3) {
					sprintf(msg, "Retry Pkt %d (Att %d)...\r\n", packet_id,
							retry_count + 1);
					HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
							100);
					retry_count++;
				} else {
					HAL_UART_Transmit(huart_debug,
							(uint8_t*) "Failed after retries.\r\n", 23, 100);
					finished = 1;
				}
			}
		}
	}
}

void Get_Feature(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug)	//Not work
{
	char cmd[] = "AT+GET+FEATURE+25\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		uint16_t lenght = (response_buffer[1] << 8) | response_buffer[2];
		sprintf(msg, "The lenght received from module is %d\r\n", lenght);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to get lenght from module 0x%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief  Gets the number of valid fingerprint templates stored in the module.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @return The number of enrolled users (0-63), or -1 on error.
 */

void Get_Valid_Tempcount(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+GET+VALID_TEMP_COUNT\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		uint16_t count = (response_buffer[1] << 8) | response_buffer[2];
		sprintf(msg, "The valid Temp count received from module is  %d\r\n",
				count);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to get Valid Temp Count 0X%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief  Retrieves a Registered User Template (Robust Version).
 * @param  user_id: The User ID (0-63) to read.
 */
void Get_User_Temp(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t user_id) {
	char cmd[50];
	char msg[100];

	// Buffer: Templates are typically 512-1000 bytes.
	// We allocate 2000 to be safe + padding for echoes.
	static uint8_t rx_buf[2000];

	// --- STEP 1: PREPARE ---
	HAL_Delay(50); // Critical delay to let module stabilize

	// Construct Command: AT+GET+USER_TEMP + Feature(1) + UserID
	sprintf(cmd, "AT+GET+USER_TEMP+1+%d\r\n", user_id);

	// Flush RX Buffer (Remove old garbage/echoes)
	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	// --- STEP 2: SEND & RECEIVE ---
	sprintf(msg, "Requesting Template for User %d...\r\n", user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	memset(rx_buf, 0xFF, sizeof(rx_buf)); // Fill with 0xFF to see end of data
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Receive Response (OneShot)
	// We ask for 1500 bytes. The timeout is generous (3000ms).
	// We accept HAL_TIMEOUT because the template is likely smaller than 1500 bytes.
	HAL_UART_Receive(huart_module, rx_buf, 1500, 3000);

	// --- STEP 3: ANALYZE ---
	// Scan for Status Code. We look for 0x00 (Success) or 0x0B (Invalid ID)
	int status_idx = -1;
	uint8_t status = 0xFF;

	for (int i = 0; i < 100; i++) // Scan first 100 bytes (skips Echo)
			{
		// 0x00 = Success
		// 0x0B = Address/ID out of range (User doesn't exist)
		// 0x01 = Packet Error
		if (rx_buf[i] == 0x00 || rx_buf[i] == 0x0B || rx_buf[i] == 0x01) {
			status_idx = i;
			status = rx_buf[i];
			break;
		}
	}

	if (status_idx != -1) {
		if (status == 0x00) // Success
				{
			// Parse Length (Big-Endian: High Byte First) [Source: 343]
			// Length bytes are at status_idx + 1 and + 2
			uint16_t len = (rx_buf[status_idx + 1] << 8)
					| rx_buf[status_idx + 2];

			sprintf(msg, ">> Success! Template Length: %d bytes (Idx %d)\r\n",
					len, status_idx);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

			// DATA DUMP (HEX)
			// Valid data starts at: &rx_buf[status_idx + 3]
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Template Data (HEX):\r\n", 22, 100);

			for (int k = 0; k < len; k++) {
				sprintf(msg, "%02X ", rx_buf[status_idx + 3 + k]);
				HAL_UART_Transmit(huart_debug, (uint8_t*) msg, 3, 50);

				// Newline every 16 bytes
				if ((k + 1) % 16 == 0)
					HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 50);
			}
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "\r\n--- End of Template ---\r\n", 27, 100);
		} else if (status == 0x0B) {
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Error: User ID does not exist (0x0B).\r\n", 39,
					100);
		} else {
			sprintf(msg, "Error: Module returned 0x%02X (Check UserID?)\r\n",
					status);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		}
	} else {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Timeout/Fail. No Status Byte found.\r\n", 37, 100);
		// Debug Dump to see what we got
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Dump first 10 bytes: ", 21,
				100);
		for (int d = 0; d < 10; d++) {
			sprintf(msg, "%02X ", rx_buf[d]);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, 3, 50);
		}
		HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 50);
	}
}
/*
 void Get_User_Temp(UART_HandleTypeDef *huart_module,
 UART_HandleTypeDef *huart_debug, uint16_t feature, uint16_t user_id) {
 char cmd[40];
 sprintf(cmd, "AT+GET+USER_TEMP+%d+%d\r\n", feature, user_id);
 char msg[100];

 static uint8_t rx_buffer[1200];
 memset(rx_buffer, 0, sizeof(rx_buffer));
 uint8_t junk;
 while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
 ;
 HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

 HAL_StatusTypeDef Rtn_Status = HAL_UART_Receive(huart_module,
 (uint8_t*) rx_buffer, 1200, HAL_MAX_DELAY);
 int response_index = rx_buffer[0];
 if (response_index == 0x00 && Rtn_Status == HAL_OK) {
 uint16_t length = (rx_buffer[response_index + 1] << 8)
 | rx_buffer[response_index + 2];
 sprintf(msg, "Success! Length: %d\r\n", length);
 HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

 if (length > 0 && length < 1024) {
 HAL_UART_Transmit(huart_debug, (uint8_t*) "Data (HEX): ", 12, 100);
 for (int k = 0; k < length; k++) {
 char hex[10];
 sprintf(hex, "%02X ", rx_buffer[response_index + 3 + k]);
 HAL_UART_Transmit(huart_debug, (uint8_t*) hex, 3, 50);
 }
 HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 50);
 }
 } else {
 HAL_UART_Transmit(huart_debug,
 (uint8_t*) "No valid response found.\r\n", 26, 100);
 HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 50);
 }
 }*/
/**
 * @brief  Deletes all user registered fingers from the module cache.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 **/
void Delete_AllUsers(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+DEL_ALL_USER\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		sprintf(msg, "The All users id are deleted\r\n");
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to delete all users id 0X%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

void Get_Module(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+MODULE\r\n";
	char msg[100];

	// One large buffer to hold the entire response (3 header + 1024 data + extra)
	static uint8_t big_buf[10];
	memset(big_buf, 0, sizeof(big_buf));

	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);
	HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, big_buf, 3, 2000);

	if (ret != HAL_OK) {
		// This is the expected failure (Status 3) if this method also fails.
		sprintf(msg, "Failed. HAL_UART_Receive Status: %d\r\n", ret);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return;
	}
	uint8_t response_code = big_buf[0];
	if (response_code == 0x00) {
		// Byte 1 is the MCU Model (P1)
		uint8_t mcu_model = big_buf[1];
		sprintf(msg, "mcu_model received from module: 0x%02X\r\n", mcu_model);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		// Byte 2 is the Sensor Model (P2)
		uint8_t sensor_model = big_buf[2];
		sprintf(msg, "sensor_model received from module: 0x%02X\r\n",
				sensor_model);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	}
}
/**
 * @brief  Deletes registed finger from the module cache storage.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id: User id to be delete from module cache
 **/
void Del_User(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug,
		uint8_t user_id) {
	char cmd[25];
	sprintf(cmd, "AT+DEL_THE_USER+%d\r\n", (uint16_t) user_id);
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		sprintf(msg, "The user id %d is deleted\r\n", (uint16_t) user_id);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to delete user id: %d, 0X%02X\r\n",
				(uint16_t) user_id, response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief Flushes the UART RX buffer by reading until it's empty.
 * @param huart: The UART_HandleTypeDef to flush.
 */
void UART_Flush_RX(UART_HandleTypeDef *huart) {
	uint8_t temp_buf;
	// Set a very short timeout (1ms)
	// Read bytes as long as the receive function returns OK (meaning it found a byte)
	while (HAL_UART_Receive(huart, &temp_buf, 1, 1) == HAL_OK) {
		// Do nothing with the byte, just discard it
	}
}

/**
 * @brief Sends AT+GET+DEVICEINFO and reads the entire response in one shot.
 * @param huart_module: The UART_HandleTypeDef connected to the A600 (e.g., huart3).
 * @param huart_debug:  The UART_HandleTypeDef connected to your PC (e.g., huart2).
 */
void Get_Device_Info(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	const char *cmd = "AT+GET+DEVICEINFO\r\n";
	char msg[120];

	// One large buffer to hold the entire response (3 header + 1024 data + extra)
	static uint8_t big_buf[100];
	memset(big_buf, 0, sizeof(big_buf));

	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, big_buf, 100, 5000);

	// --- STEP 2: ALL PRINTING, NO RECEIVING ---

	if (ret != HAL_OK) {
		// This is the expected failure (Status 3) if this method also fails.
		sprintf(msg, "Failed. HAL_UART_Receive Status: %d\r\n", ret);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return;
	}

	// If we got here, ret == HAL_OK!
	// Now we can safely parse the buffer we received.
	uint8_t response_code = big_buf[0];
	if (response_code == 0x00) {
		uint16_t info_length = (big_buf[1] << 8) | big_buf[2];

		sprintf(msg, "Receive OK. Module reports length: %d\r\n", info_length);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

		if (info_length == 1024) {
			HAL_UART_Transmit(huart_debug, (uint8_t*) "Device Info: '", 15,
					100);

			// Print the data, which starts at index 3
			HAL_UART_Transmit(huart_debug, &big_buf[3], info_length, 1000);
			HAL_UART_Transmit(huart_debug, (uint8_t*) "'\r\n", 3, 100);
		}
		/* char* device_info_string = (char*)&big_buf[3];
		 sprintf(msg, "Device Info (Clean): '%s'\r\n", device_info_string);
		 HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 1000);*/
	} else {
		// The module sent an error code
		sprintf(msg, "Failed. Module Error Code: 0x%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief  Sets Bandrate according to given table in datasheet.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  Mode: Mode number from datasheet for setting bandrate
 **/
void Set_BandRate(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t Mode) {
	char cmd[30];
	sprintf(cmd, "AT+SET+BANDRATE+%d\r\n", Mode);
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		sprintf(msg, "The Bandrate set on mode %d\r\n", Mode);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	} else {
		sprintf(msg, "Failed to set Bandrate on mode %d, 0X%02X\r\n", Mode,
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}
/**
 * @brief  Gets firmware version from module.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 **/
void Get_Firm_Version(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+FWVER\r\n";
	char msg[100];
	uint8_t response_buffer[10];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		/*				uint8_t major_version = response_buffer[1];
		 uint8_t minor_version = response_buffer[2];

		 // Combine them for the raw HEX value
		 uint16_t version_raw_hex = (major_version << 8) | minor_version;

		 // Print in a more useful format
		 sprintf(msg, "Firmware Version (Major.Minor): %d.%d (Raw HEX: 0x%04X)\r\n",
		 major_version,
		 minor_version,
		 version_raw_hex);

		 HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);*/
		uint16_t version = (response_buffer[1] << 8) | response_buffer[2];
		sprintf(msg, "The Firmware version we get from module is : %d\r\n",
				version);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		/*for(int i=0; i<8; i++)
		 {
		 sprintf(msg, "Get Response: 0x%02X\r\n", response_buffer[i]);
		 HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
		 }*/
	} else {
		sprintf(msg, "Failed to get Firmware version, 0X%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/**
 * @brief  Guides a user through the 3-step fingerprint enrollment process.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id:      The ID (0-63) to store the new fingerprint.
 * @return HAL_OK on success, HAL_ERROR on failure.
 */
HAL_StatusTypeDef Enroll_New_Finger(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t user_id) {
	char cmd[50];       // To build the command string
	char msg[100];      // To build the debug message
	uint8_t response_buffer[512]; // Buffer to hold response
	uint8_t response_code;
	uint32_t enroll_timeout = 5500; // 5.5s, must be > P1 (5s)

	// Check for valid ID
	if (user_id > 63) {
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Error: ID must be 0-63.\r\n",
				26, 100);
		return HAL_ERROR;
	}

	// --- PRESS 1 ---
	sprintf(msg, "Enrolling at ID %d. Place finger...\r\n", user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// P1=25 (5s timeout), P2=1 (press 1), P3=user_id
	sprintf(cmd, "AT+ENROLL+25+1+%d\r\n", user_id);

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			enroll_timeout, response_buffer, sizeof(response_buffer));

	if (response_code != 0x00) {
		sprintf(msg, "Error on press 1. Code: 0x%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return HAL_ERROR;
	}

	HAL_UART_Transmit(huart_debug, (uint8_t*) "Success. Lift finger...\r\n", 25,
			100);
	HAL_Delay(1000); // Wait 1s to force user to lift finger

	// --- PRESS 2 ---
	HAL_UART_Transmit(huart_debug, (uint8_t*) "Place same finger again...\r\n",
			28, 100);

	// P1=25, P2=2 (press 2), P3=user_id
	sprintf(cmd, "AT+ENROLL+25+2+%d\r\n", user_id);
	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			enroll_timeout, response_buffer, sizeof(response_buffer));

	if (response_code != 0x00) {
		sprintf(msg, "Error on press 2. Code: 0x%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return HAL_ERROR;
	}

	HAL_UART_Transmit(huart_debug, (uint8_t*) "Success. Lift finger...\r\n", 25,
			100);
	HAL_Delay(1000); // Wait 1s

	// --- PRESS 3 (FINAL) ---
	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "Place finger one last time...\r\n", 31, 100);

	// P1=25, P2=3 (press 3), P3=user_id
	sprintf(cmd, "AT+ENROLL+25+3+%d\r\n", user_id);
	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			enroll_timeout, response_buffer, sizeof(response_buffer));

	if (response_code != 0x00) {
		sprintf(msg, "Error on press 3. Code: 0x%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return HAL_ERROR;
	}

	// --- ALL DONE ---
	sprintf(msg, "Enrollment for ID %d SUCCESS!\r\n", user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	return HAL_OK;
}

/**
 * @brief  Gets the 8-byte bitmap of all enrolled users (0-63).
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  out_list_buffer: A pointer to an 8-byte array to store the result.
 * @return HAL_OK on success, HAL_ERROR on failure.
 */
HAL_StatusTypeDef Get_Enrolled_List(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t *out_list_buffer) {
	char cmd[] = "AT+GET+ENROLLED_LIST\r\n";
	char msg[100];
	uint8_t response_buffer[20]; // Need at least 1 (code) + 8 (data) = 9 bytes
	uint8_t response_code;
	uint32_t cmd_timeout = 500; // This is a fast command

	// --- Step 1: Send the Command ---
	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	// --- Step 2: Process the Response ---
	if (response_code == 0x00) // 0x00 = success
			{
		// Success. The data starts at response_buffer[1] and is 8 bytes long
		// [cite: 371]
		memcpy(out_list_buffer, &response_buffer[1], 8);

		HAL_UART_Transmit(huart_debug, (uint8_t*) "Got enrolled list.\r\n", 22,
				100);
		for (int i = 0; i < 8; i++) {
			sprintf(msg, "Get List byte %d. ID no: 0x%02X\r\n", i,
					out_list_buffer[i]);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		}
		return HAL_OK;
	} else {
		// FAILURE.
		sprintf(msg, "Get List failed. Error Code: 0x%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		return HAL_ERROR;
	}
}

/**
 * @brief  Checks the 8-byte list to see if a specific ID is used.
 * @param  id: The ID to check (0-63)
 * @param  list_buffer: The 8-byte buffer from Get_Enrolled_List
 * @return 1 if used, 0 if free.
 */
uint8_t is_id_used(uint8_t id, uint8_t *list_buffer) {
	if (id > 63)
		return 1; // Invalid ID, treat as "used"

	// Find which byte holds our ID (0-7)
	uint8_t byte_index = id / 8; // e.g., ID 10 is in byte 1 (IDs 8-15)

	// Find which bit in that byte holds our ID (0-7)
	uint8_t bit_index = id % 8;  // e.g., ID 10 is bit 2 of that byte

	// Check if that specific bit is set to 1
	if ((list_buffer[byte_index] & (1 << bit_index)) != 0) {
		return 1; // Bit is 1, ID is used
	}

	return 0; // Bit is 0, ID is free
}

/**
 * @brief  Scans the enrolled list to find the first available ID (0-63).
 * @param  list_buffer: The 8-byte buffer from Get_Enrolled_List
 * @return The first free ID (0-63), or -1 if the database is full.
 */
int16_t find_first_free_id(uint8_t *list_buffer) {
	for (int16_t id = 0; id <= 63; id++) {
		if (is_id_used(id, list_buffer) == 0) {
			// This ID is free!
			return id;
		}
	}

	// No free IDs were found
	return -1;
}
int myatoi(unsigned char *str) {
	int result = 0;
	int i = 0;

	// Convert digits to integer
	while (str[i] >= '0' && str[i] <= '9') {
		result = result * 10 + (str[i] - '0');
		i++;
	}
	return result;
}
/**
 * @brief  Scans a finger and verifies it against a *specific* user ID (1:1).
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id:      The ID (0-63) you want to check against.
 * @return HAL_OK on success (it's a match), HAL_ERROR on failure (no match/error).
 */
HAL_StatusTypeDef Verify_Finger(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t user_id) {
	char cmd[50];
	char msg[100];
	uint8_t response_buffer[512]; // Buffer to hold response
	uint8_t response_code;
	uint32_t verify_timeout = 5500; // 5.5s, must be > P1 (5s)

	// Check for valid ID
	if (user_id > 63) {
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Error: ID must be 0-63.\r\n",
				26, 100);
		return HAL_ERROR;
	}

	// --- Step 1: Send the Verify Command ---
	sprintf(msg, "Place finger to verify for ID %d...\r\n", user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// P1=25 (5s timeout), P2=user_id
	sprintf(cmd, "AT+VERIFY+25+%d\r\n", user_id);

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			verify_timeout, response_buffer, sizeof(response_buffer));

	// --- Step 2: Process the Response ---
	if (response_code == 0x00) {
		// SUCCESS! It is a match for that ID.
		sprintf(msg, "Verified! This is User ID: %d\r\n", user_id);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

		return HAL_OK;
	} else {
		// FAILURE. An error occurred or it's not a match.
		if (response_code == 0x08) // 0x08 = Fingerprints do not match
				{
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Verification failed: No match.\r\n", 31, 100);
		} else if (response_code == 0x1C) // 0x1C = Get image timed out
				{
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Scan timed out, no finger detected.\r\n", 36,
					100);
		} else {
			// Other error
			sprintf(msg, "Verify failed. Error Code: 0x%02X\r\n",
					response_code);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		}

		return HAL_ERROR;
	}
}

/**
 * @brief  Scans a finger and verifies it with database finds user ID (1:N).
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @return HAL_OK on success (it's a match), HAL_ERROR on failure (no match/error).
 */
HAL_StatusTypeDef Identify_Finger(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+IDENTIFY+25\r\n";
	char msg[100];
	uint8_t response_buffer[512]; // Buffer to hold response
	uint8_t response_code;
	uint32_t verify_timeout = 5500; // 5.5s, must be > P1 (5s)

	// --- Step 1: Send the Verify Command ---
	sprintf(msg, "Place finger to Identify and find ID...\r\n");
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			verify_timeout, response_buffer, sizeof(response_buffer));

	// --- Step 2: Process the Response ---
	if (response_code == 0x00) {
		uint16_t Id = response_buffer[1];
		uint16_t score = (response_buffer[2] << 8) | response_buffer[3];
		// SUCCESS! It is a match for that ID.
		sprintf(msg,
				"Identified! The placed Finger User ID: %d and Score: %d\r\n",
				Id, score);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

		return HAL_OK;
	} else {
		// FAILURE. An error occurred or it's not a match.
		if (response_code == 0x08) // 0x08 = Fingerprints do not match
				{
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Verification failed: No match.\r\n", 31, 100);
		} else if (response_code == 0x1C) // 0x1C = Get image timed out
				{
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Scan timed out, no finger detected.\r\n", 36,
					100);
		} else {
			// Other error
			sprintf(msg, "Verify failed. Error Code: 0x%02X\r\n",
					response_code);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		}

		return HAL_ERROR;
	}
}
/**
 * @brief  Gets Serial number from module.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 **/
void Get_Serial(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+GET+SN\r\n";
	char msg[100];
	uint8_t response_buffer[30];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		uint16_t length = (response_buffer[1] << 8) | response_buffer[2];
		sprintf(msg, "The length of serial number is %d \r\n", length);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		HAL_UART_Transmit(huart_debug, (uint8_t*) (response_buffer + 3),
				strlen(response_buffer + 3), 100);
		HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 3, 100);
	} else {
		sprintf(msg, "Failed to get Serial number, 0X%02X\r\n", response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

void Get_FMRFIRIMAGE(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd1[] = "AT+PROBE+FMRFIRFINGER+0+25+6\r\n";
	char cmd2[] = "AT+GET+FMRFIRIMAGE+0\r\n";
	uint8_t msg[100];
	uint8_t response_buffer[100];
	static uint8_t rx_buf[20000];
	memset(rx_buf, 0, sizeof(rx_buf));
	memset(response_buffer, '@', 100);
	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_module, (uint8_t*) cmd1, strlen(cmd1), 1000);
	HAL_StatusTypeDef Rtn_status = HAL_UART_Receive(huart_module,
			response_buffer, 50, 6000);

	if (response_buffer[0] == 0x00) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Finger Captured! Downloading ISO Data...\r\n", 41,
				100);
		while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
			;
		HAL_UART_Transmit(huart_module, (uint8_t*) cmd2, strlen(cmd2), 1000);
		HAL_UART_Receive(huart_module, rx_buf, 10000, 4000);
		int fmr_idx = -1;
		int fir_idx = -1;
		char tmp[20];
		// 1. Scan for the first Header (FMR)
		for (int i = 0; i < 5000; i++) {
			if (rx_buf[i] == 0xA5 && rx_buf[i + 1] == 0xA5
					&& rx_buf[i + 2] == 0xA5 && rx_buf[i + 3] == 0xA5) {
				fmr_idx = i;
				break;
			}
		}

		if (fmr_idx != -1) {
			// 2. Calculate FMR Length (Little-Endian: Low Byte First)
			// Indices relative to header start: +4, +5, +6, +7
			uint32_t fmr_len = rx_buf[fmr_idx + 4] | (rx_buf[fmr_idx + 5] << 8)
					| (rx_buf[fmr_idx + 6] << 16) | (rx_buf[fmr_idx + 7] << 24);
			HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\nRaw Length Bytes: ",
					20, 100);
			for (int k = 0; k < 30; k++) {
				sprintf(tmp, "%02X ", rx_buf[fmr_idx + 4 + k]); // Skip 4 header bytes
				HAL_UART_Transmit(huart_debug, (uint8_t*) tmp, 3, 100);
			}
			HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 100);
			sprintf(msg, ">> Valid FMR Found! Length: %lu bytes\r\n", fmr_len);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

			// Print the "FMR" tag to prove it's valid
			HAL_UART_Transmit(huart_debug, (uint8_t*) "   Signature: ", 14,
					100);
			HAL_UART_Transmit(huart_debug, &rx_buf[fmr_idx + 8], 3, 100); // Prints 'FMR'
			HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 100);

			// 3. Find the FIR Header (Image)
			// The FIR header should be AFTER the FMR data.
			// Start searching from: fmr_idx + 4 (len bytes) + fmr_len (data bytes)
			int search_start = fmr_idx + 4 + fmr_len;

			for (int i = search_start; i < search_start + 100; i++) {
				if (rx_buf[i] == 0xA5 && rx_buf[i + 1] == 0xA5
						&& rx_buf[i + 2] == 0xA5 && rx_buf[i + 3] == 0xA5) {
					fir_idx = i;
					break;
				}
			}

			if (fir_idx != -1) {
				// 4. Calculate FIR Length (Little-Endian)
				uint32_t fir_len = rx_buf[fir_idx + 4]
						| (rx_buf[fir_idx + 5] << 8)
						| (rx_buf[fir_idx + 6] << 16)
						| (rx_buf[fir_idx + 7] << 24);
				HAL_UART_Transmit(huart_debug,
						(uint8_t*) "\r\nRaw Length Bytes: ", 20, 100);
				for (int k = 0; k < 8; k++) {
					sprintf(tmp, "%02X ", rx_buf[fir_idx + 4 + k]); // Skip 4 header bytes
					HAL_UART_Transmit(huart_debug, (uint8_t*) tmp, 3, 100);
				}
				HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 100);
				sprintf(msg, ">> Valid FIR Found! Length: %lu bytes\r\n",
						fir_len);
				HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg),
						100);

				// The FIR data usually starts with "FIR" just like FMR started with "FMR"
				HAL_UART_Transmit(huart_debug, (uint8_t*) "   Signature: ", 14,
						100);
				HAL_UART_Transmit(huart_debug, &rx_buf[fir_idx + 8], 3, 100);
				HAL_UART_Transmit(huart_debug, (uint8_t*) "\r\n", 2, 100);
			} else {
				HAL_UART_Transmit(huart_debug,
						(uint8_t*) "FIR Header not found immediately after FMR.\r\n",
						40, 100);
			}
		}
		if (fmr_idx == -1 && fir_idx == -1) {
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Download failed (No Headers found).\r\n", 36,
					100);
		}
	} else {
		sprintf(msg, "Failed to detect the finger Error code: 0x%02X\r\n",
				response_buffer[0]);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

/*
 *
 * @brief Captures a finger and immediately downloads the ISO FMR & FIR data.
 * @param huart_module: UART connected to A600.
 * @param huart_debug: UART connected to PC.

 void Capture_And_Get_ISO_Data(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug)
 {
 char cmd[50];
 char msg[100];
 uint8_t rx_buf[100]; // Buffer for Probe response

 // We need a large buffer for the ISO data download.
 // FMR is small (~500 bytes), but FIR is large (~90KB to 120KB).
 // Ensure your MCU has enough RAM! If not, you must stream it to SD/Flash.
 // For this example, we assume a buffer size that fits FMR + a chunk of FIR.
 static uint8_t iso_data_buf[20000];

 // --- STEP 1: PROBE FINGER (Capture & Generate) ---
 // AT+PROBE+FMRFIRFINGER + Mode(0) + Timeout(25=5s) + PacketSize(6=36KB)
 // We use Packet Size 6 (36864 bytes) to try and get large chunks.
 sprintf(cmd, "AT+PROBE+FMRFIRFINGER+0+25+4\r\n");

 // Flush RX
 uint8_t junk;
 while(HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK);

 HAL_UART_Transmit(huart_debug, (uint8_t*)"Place Finger (Waiting 5s)...\r\n", 29, 100);
 HAL_UART_Transmit(huart_module, (uint8_t*)cmd, strlen(cmd), 1000);

 // Wait for response (Timeout > 5s)
 HAL_UART_Receive(huart_module, rx_buf, 50, 6000);

 // Analyze Probe Response
 int idx = -1;
 for (int i = 0; i < 40; i++)
 {
 if (rx_buf[i] == 0x00) // Success
 {
 idx = i;
 break;
 }
 else if (rx_buf[i] == 0x02 || rx_buf[i] == 0x1C) // No Finger/Timeout
 {
 HAL_UART_Transmit(huart_debug, (uint8_t*)"No finger detected.\r\n", 20, 100);
 return;
 }
 }

 if (idx != -1)
 {
 // Probe Successful! The module has generated the data.
 // We can ignore the length returned here and just start downloading.
 HAL_UART_Transmit(huart_debug, (uint8_t*)"Finger Captured! Downloading ISO Data...\r\n", 41, 100);

 // --- STEP 2: DOWNLOAD DATA (Get FMR & FIR) ---
 // We request Packet 0. If the data is huge, we might need Packet 1, etc.
 // Format: AT+GET+FMRFIRIMAGE+0

 sprintf(cmd, "AT+GET+FMRFIRIMAGE+0\r\n");

 // Flush RX before this large transfer
 while(HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK);

 HAL_UART_Transmit(huart_module, (uint8_t*)cmd, strlen(cmd), 1000);

 // Receive Data
 // We ask for a large chunk (e.g., 10000 bytes) with a decent timeout.
 HAL_StatusTypeDef ret = HAL_UART_Receive(huart_module, iso_data_buf, 10000, 4000);

 // --- STEP 3: PARSE & PRINT RESULTS ---
 // We look for the "A5 A5 A5 A5" headers.

 int fmr_idx = -1;
 int fir_idx = -1;

 // Scan for headers
 for (int i = 0; i < 5000; i++)
 {
 if (iso_data_buf[i] == 0xA5 && iso_data_buf[i+1] == 0xA5 && iso_data_buf[i+2] == 0xA5 && iso_data_buf[i+3] == 0xA5)
 {
 if (fmr_idx == -1)
 fmr_idx = i; // First header is FMR
 else
 {
 fir_idx = i; // Second header is FIR
 break;
 }
 }
 }

 if (fmr_idx != -1)
 {
 // Extract FMR Length (4 bytes after header)
 uint32_t fmr_len = (iso_data_buf[fmr_idx+4] << 24) | (iso_data_buf[fmr_idx+5] << 16) |
 (iso_data_buf[fmr_idx+6] << 8)  | iso_data_buf[fmr_idx+7];

 sprintf(msg, ">> Found FMR Record! Length: %lu bytes\r\n", fmr_len);
 HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
 }

 if (fir_idx != -1)
 {
 // Extract FIR Length (4 bytes after header)
 uint32_t fir_len = (iso_data_buf[fir_idx+4] << 24) | (iso_data_buf[fir_idx+5] << 16) |
 (iso_data_buf[fir_idx+6] << 8)  | iso_data_buf[fir_idx+7];

 sprintf(msg, ">> Found FIR Record! Length: %lu bytes\r\n", fir_len);
 HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
 }

 if (fmr_idx == -1 && fir_idx == -1)
 {
 HAL_UART_Transmit(huart_debug, (uint8_t*)"Download failed (No Headers found).\r\n", 36, 100);
 }
 }
 else
 {
 HAL_UART_Transmit(huart_debug, (uint8_t*)"Probe Failed (Unknown Response).\r\n", 33, 100);
 }
 }
 */
void JPEG_Compression_Ratio(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t mode) {
	char cmd[35];
	sprintf(cmd, "AT+SET+JPEGCOMPRESSIONRATIO+%d\r\n", mode);
	char msg[100];
	uint8_t response_buffer[30];
	uint8_t response_code;
	uint32_t cmd_timeout = 2000;

	response_code = A600_Execute_Command(huart_module, huart_debug, cmd,
			cmd_timeout, response_buffer, sizeof(response_buffer));

	if (response_code == 0x00) {
		if (mode == 0) {
			sprintf(msg, "Successfully set compression ratio, mode %d\r\n",
					mode);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		} else if (mode == 1) {
			sprintf(msg, "Successfully set compression ratio, mode %d\r\n",
					mode);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		} else if (mode == 2) {
			sprintf(msg, "Successfully set compression ratio, mode %d\r\n",
					mode);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		}
	} else {
		sprintf(msg, "Failed to set compression ratio, 0X%02X\r\n",
				response_code);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

void Probe_Jpeg_Finger(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug) {
	char cmd[] = "AT+PROBE+JPEGFINGER+0+25+5\r\n";
	char msg[100];

	uint8_t rx_buf[100];
	memset(rx_buf, 0, sizeof(rx_buf));

	uint8_t junk;
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "Waiting for finger (5s max)...\r\n", 32, 100);
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// TIMEOUT MUST BE > 5000ms because P2=25 (5 seconds)
	HAL_UART_Receive(huart_module, rx_buf, 50, 6000);

	uint8_t status = rx_buf[0];

	if (status == 0x00) // Success
			{
		// Bytes are at offsets +1, +2, and +3 relative to the Status Code (idx)
		uint8_t len_high = rx_buf[1];
		uint8_t len_mid = rx_buf[2];
		uint8_t len_low = rx_buf[3];

		// Combine them into a single 32-bit integer
		// We shift High by 16, Mid by 8, and leave Low as is.
		uint32_t len = ((uint32_t) len_high << 16) | ((uint32_t) len_mid << 8)
				| len_low;

		sprintf(msg, "Finger Detected! Image Size: %lu bytes\r\n", len);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
		// sprintf(msg,"Received data: 0x%02X  0x%02X  0x%02X  0x%02X\r\n", rx_buf[0], rx_buf[1], rx_buf[2], rx_buf[3]);
		//HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
	} else if (status == 0x1C) // Timeout
			{
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Timeout: No finger placed.\r\n", 28, 100);
	} else if (status == 0x02) // No finger
			{
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Error: No finger detected.\r\n", 28, 100);
	} else {
		sprintf(msg, "Error Code: 0x%02X\r\n", status);
		HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	}
}

void Led_Test(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug) {
	char cmd5[] = "AT+GET+LEDSTATUS+2\r\n";   // Command to send
	char cmd4[] = "AT+SET+LEDSTATUS+2+1\r\n";   // Command to send
	char cmd3[] = "AT+SET+LEDSTATUS+2+0\r\n";   // Command to send
	// char cmd2[] = "AT+SET+LEDSTATUS+3+0\r\n";   // Command to send
	// char cmd1[] = "AT+SET+LEDSTATUS+3+1\r\n";   // Command to send
	// char cmd[] = "AT+GET+LEDSTATUS+3\r\n";   // Command to send
	uint32_t timeout = 5500;
	uint8_t response_buffer[10];

	while (1) {
		//A600_Execute_Command(huart_module, huart_debug, cmd4, timeout, response_buffer, sizeof(response_buffer));
		HAL_UART_Transmit(huart_module, (uint8_t*) cmd4, strlen(cmd4), 1000);
		HAL_Delay(1000);
		//A600_Execute_Command(huart_module, huart_debug, cmd5, timeout, response_buffer, sizeof(response_buffer));
		HAL_UART_Transmit(huart_module, (uint8_t*) cmd5, strlen(cmd5), 1000);
		HAL_Delay(1000);
		//A600_Execute_Command(huart_module, huart_debug, cmd3, timeout, response_buffer, sizeof(response_buffer));
		HAL_UART_Transmit(huart_module, (uint8_t*) cmd3, strlen(cmd3), 1000);
		HAL_Delay(1000);
		//A600_Execute_Command(huart_module, huart_debug, cmd5, timeout, response_buffer, sizeof(response_buffer));
		HAL_UART_Transmit(huart_module, (uint8_t*) cmd5, strlen(cmd5), 1000);
		HAL_Delay(1000);
	}

}

uint32_t Menu(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug) {
	uint8_t choice, packet_code, mode, user_id;
	printf("----------MENU----------\r\n");
	printf("---A. GET_IMAGE_SIZE---\r\n");
	printf("---B. GET_FINGER_STATUS---\r\n");
	printf("---C. GET_FINGER_IMAGE---\r\n");
	printf("---D. GET_FEATURE_OF_IMAGE---\r\n");
	printf("---E. GET_VALID_TEMP_COUNT---\r\n");
	printf("---F. GET_USER_TEMP---\r\n");
	printf("---G. DELETE_ALL_USERS---\r\n");
	printf("---H. GET_MODULE---\r\n");
	printf("---I. DELETE_ONE_USER---\r\n");
	printf("---J. GET_DEVICE_INFO---\r\n");
	printf("---K. SET_BAND_RATE---\r\n");
	printf("---L. GET_FIRM_VERSION---\r\n");
	printf("---M. ENROLL_NEW_FINGER---\r\n");
	printf("---N. GET_ENROLL_LIST---\r\n");
	printf("---O. VERIFY_FINGER---\r\n");
	printf("---P. IDENTIFY_FINGER---\r\n");
	printf("---Q. GET_SERIAL_DETIAL---\r\n");
	printf("---R. LED_TEST---\r\n");
	printf("---S. JPEG_COMPRESSION_RATIO---\r\n");
	printf("---T. GET_FMRFIRIMAGE---\r\n");
	printf("---U. GET_ISO_DATA---\r\n");
	printf("---V. DOWNLOAD_JPEG---\r\n");
	printf("---W. GET_RAW_IMAGE---\r\n");
	printf("---X. DOWNLOAD_ISO_IMAGE---\r\n");
	printf("---Y. EXIT FROM MENU---\r\n");
	printf("---Enter your choice---\r\n");
	L1: HAL_UART_Receive(huart_debug, &choice, 1, HAL_MAX_DELAY);

	switch (choice) {
	case 'A':
		Get_Image_Size(huart_module, huart_debug);
		break;
	case 'B':
		Get_Finger_Status(huart_module, huart_debug);
		break;
	case 'C':
		printf("\r\nEnter Packet Code:\r\n ");
		while (HAL_UART_Receive(huart_debug, packet_code, 1, 2000) == HAL_OK)
			;
		Get_FIRIMAGE(huart_module, huart_debug, packet_code);
		break;
	case 'D':
		Get_Feature(huart_module, huart_debug);
		break;
	case 'E':
		Get_Valid_Tempcount(huart_module, huart_debug);
		break;
	case 'F':
		printf("\r\nEnter user id: \r\n");
		while (HAL_UART_Receive(huart_debug, user_id, 1, 2000) == HAL_OK)
			;
		Get_User_Temp(huart_module, huart_debug, user_id);
		break;
	case 'G':
		Delete_AllUsers(huart_module, huart_debug);
		break;
	case 'H':
		Get_Module(huart_module, huart_debug);
		break;
	case 'I':
		printf("\r\nEnter user id: \r\n");
		while (HAL_UART_Receive(huart_debug, user_id, 1, 2000) == HAL_OK)
			;
		Del_User(huart_module, huart_debug, user_id);
		break;
	case 'J':
		Get_Device_Info(huart_module, huart_debug);
		break;
	case 'K':
		printf("\r\nEnter mode number: \r\n");
		while (HAL_UART_Receive(huart_debug, mode, 1, 2000) == HAL_OK)
			;
		Set_BandRate(huart_module, huart_debug, mode);
		break;
	case 'L':
		Get_Firm_Version(huart_module, huart_debug);
		break;
	case 'M':
		printf("\r\nEnter user id: \r\n");
		while (HAL_UART_Receive(huart_debug, user_id, 1, 2000) == HAL_OK)
			;
		Enroll_New_Finger(huart_module, huart_debug, user_id);
		break;
	case 'N':
		uint8_t enrolled_list[8]; // Array to hold the 8-byte list
		Get_Enrolled_List(huart_module, huart_debug, enrolled_list);
		break;
	case 'O':
		printf("\r\nEnter user id: \r\n");
		while (HAL_UART_Receive(huart_debug, (uint8_t*) user_id, 1, 2000)
				== HAL_OK)
			;
		Verify_Finger(huart_module, huart_debug, user_id);
		break;
	case 'P':
		Identify_Finger(huart_module, huart_debug);
		break;
	case 'Q':
		Get_Serial(huart_module, huart_debug);
		break;
	case 'R':
		Led_Test(huart_module, huart_debug);
		break;
	case 'S':
		printf("\r\nEnter mode number: \r\n");
		while (HAL_UART_Receive(huart_debug, mode, 1, 2000) == HAL_OK)
			;
		JPEG_Compression_Ratio(huart_module, huart_debug, mode);
		break;
	case 'T':
		Get_FMRFIRIMAGE(huart_module, huart_debug);
		break;
		//case 'U':(huart3, huart2);
		//	break;
	case 'V':
		printf("\r\nEnter packet code: \r\n");
		while (HAL_UART_Receive(huart_debug, packet_code, 1, 2000) == HAL_OK)
			;
		Capture_And_Download_JPEG(huart_module, huart_debug, packet_code);
		break;
	case 'W':
		printf("\r\nEnter packet code: \r\n");
		while (HAL_UART_Receive(huart_debug, packet_code, 1, 2000) == HAL_OK)
			;
		Capture_And_Get_Raw_Image(huart_module, huart_debug, packet_code);
		break;
	case 'X':
		Download_ISO_Feature();
		break;
	case 'Y':
		exit(0);
	default:
		printf("---Invalid Choice---\r\n");
		goto L1;
	}
	return 1;
}
// ===============================================================================
// HELPER: Delete User (Required before downloading to an ID)
// ===============================================================================
uint8_t Delete_User_Helper(UART_HandleTypeDef *huart_module, uint8_t user_id) {
	char cmd[50];
	uint8_t rx_buf[20];
	uint8_t junk;

	sprintf(cmd, "AT+DEL_THE_USER+%d\r\n", user_id);

	// Flush RX
	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		;

	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);
	HAL_UART_Receive(huart_module, rx_buf, 20, 2000);

	// Check for success (0x00)
	for (int i = 0; i < 15; i++) {
		if (rx_buf[i] == 0x00)
			return 1;
	}
	return 0;
}

// ===============================================================================
// MAIN FUNCTION: Capture Finger -> Get Real FMR -> Register as New User
// ===============================================================================
void Download_ISO_Feature(UART_HandleTypeDef *huart_module,
		UART_HandleTypeDef *huart_debug, uint8_t target_user_id) {
	char cmd[50];
	char msg[100];
	uint8_t rx_small[50];
	uint8_t junk;

	// Buffer for the raw download from module (Header + FMR + Start of FIR)
	// FMR is small (~512 bytes), but we need space for headers. 2000 is plenty.
	static uint8_t raw_rx_buf[2000];

	// Buffer to store ONLY the clean FMR data we extract
	static uint8_t clean_fmr_data[1024];

	// --- STEP 1: CAPTURE FINGER (PROBE) ---
	//AT+PROBE+FMRFIRFINGER + Mode(0) + Timeout(25) + PacketSize(1=1152 bytes)
	// We use Packet Size 1 because FMR records are small; we don't need huge chunks.
	sprintf(cmd, "AT+PROBE+FMRFIRFINGER+0+25+1\r\n");

	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		; // Flush

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "1. Place Finger to Capture (5s)...\r\n", 36, 100);
	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Wait for response
	HAL_UART_Receive(huart_module, rx_small, 50, 6000);

	// Check for Success (0x00)
	int success_idx = -1;
	for (int i = 0; i < 40; i++) {
		if (rx_small[i] == 0x00) {
			success_idx = i;
			break;
		}
		if (rx_small[i] == 0x02 || rx_small[i] == 0x1C) {
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Error: No finger/Timeout.\r\n", 27, 100);
			return;
		}
	}

	if (success_idx == -1) {
		HAL_UART_Transmit(huart_debug, (uint8_t*) "Probe Failed.\r\n", 15, 100);
		return;
	}

	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "2. Finger Captured. Retrieving FMR...\r\n", 39, 100);

	// --- STEP 2: GET FMR DATA ---
	// [cite: 529] AT+GET+FMRFIRIMAGE+0
	sprintf(cmd, "AT+GET+FMRFIRIMAGE+0\r\n");

	while (HAL_UART_Receive(huart_module, &junk, 1, 1) == HAL_OK)
		; // Flush

	HAL_UART_Transmit(huart_module, (uint8_t*) cmd, strlen(cmd), 1000);

	// Receive the chunk.  FMR comes FIRST in the stream[cite: 530].
	// We read 1500 bytes to ensure we get the full FMR record.
	HAL_UART_Receive(huart_module, raw_rx_buf, 1500, 3000);

	// --- STEP 3: EXTRACT REAL FMR DATA ---
	// We look for A5 A5 A5 A5 [cite: 530]
	int fmr_header_idx = -1;
	for (int i = 0; i < 1000; i++) {
		if (raw_rx_buf[i] == 0xA5 && raw_rx_buf[i + 1] == 0xA5
				&& raw_rx_buf[i + 2] == 0xA5 && raw_rx_buf[i + 3] == 0xA5) {
			fmr_header_idx = i;
			break;
		}
	}

	if (fmr_header_idx == -1) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Error: FMR Header not found.\r\n", 30, 100);
		return;
	}

	// Calculate Length (Little-Endian)
	// [cite: 527] implies Little-Endian for this command response.
	uint32_t fmr_len = raw_rx_buf[fmr_header_idx + 4]
			| (raw_rx_buf[fmr_header_idx + 5] << 8)
			| (raw_rx_buf[fmr_header_idx + 6] << 16)
			| (raw_rx_buf[fmr_header_idx + 7] << 24);

	sprintf(msg, ">> Found FMR! Length: %lu bytes. Copying...\r\n", fmr_len);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	if (fmr_len > sizeof(clean_fmr_data)) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Error: FMR too big for buffer.\r\n", 32, 100);
		return;
	}

	// Copy the actual FMR data to our clean buffer
	// Data starts after Header (4 bytes) + Length (4 bytes) = Offset + 8
	memcpy(clean_fmr_data, &raw_rx_buf[fmr_header_idx + 8], fmr_len);

	// --- STEP 4: PREPARE FOR UPLOAD ---
	// Important: The module might still be sending FIR (Image) data.
	// We must flush the UART completely before trying to send a new command.
	HAL_UART_Transmit(huart_debug,
			(uint8_t*) "3. Flushing UART (Draining FIR data)...\r\n", 41, 100);
	uint32_t flush_start = HAL_GetTick();
	while (HAL_GetTick() - flush_start < 500) // Flush for 500ms
	{
		HAL_UART_Receive(huart_module, &junk, 1, 10);
	}

	// Delete the target user first [cite: 547]
	sprintf(msg, "4. Deleting User ID %d...\r\n", target_user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);
	Delete_User_Helper(huart_module, target_user_id);

	// --- STEP 5: UPLOAD (DOWNLOAD_ISO_FEATURE) ---
	// AT+DOWNLOAD+ISO_FEATURE + Index + Length + Data


	// We reuse raw_rx_buf for the TX packet since we are done with it
	memset(raw_rx_buf, 0, sizeof(raw_rx_buf));

	// Create Header: "AT+DOWNLOAD+ISO_FEATURE+<ID>+<LEN>+"
	int header_len = sprintf((char*) raw_rx_buf,
			"AT+DOWNLOAD+ISO_FEATURE+%d+%lu+", target_user_id, fmr_len);

	// Append Binary Data
	memcpy(&raw_rx_buf[header_len], clean_fmr_data, fmr_len);

	// Append Terminator
	raw_rx_buf[header_len + fmr_len] = '\r';
	raw_rx_buf[header_len + fmr_len + 1] = '\n';

	int total_packet_len = header_len + fmr_len + 2;

	sprintf(msg, "5. Uploading Real FMR (%d bytes) to User %d...\r\n",
			(int) fmr_len, target_user_id);
	HAL_UART_Transmit(huart_debug, (uint8_t*) msg, strlen(msg), 100);

	// Send!
	HAL_UART_Transmit(huart_module, raw_rx_buf, total_packet_len, 2000);

	// Receive Response
	memset(rx_small, 0, sizeof(rx_small));
	HAL_UART_Receive(huart_module, rx_small, 50, 3000);

	// Check Result
	int upload_success = -1;
	for (int i = 0; i < 40; i++) {
		if (rx_small[i] == 0x00) {
			upload_success = i;
			break;
		}
		if (rx_small[i] == 0x01) {
			HAL_UART_Transmit(huart_debug,
					(uint8_t*) "Upload Failed: 0x01 (Format Error)\r\n", 36,
					100);
			return;
		}
	}

	if (upload_success != -1) {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "\r\n>>> SUCCESS! Real Fingerprint Registered. <<<\r\n",
				49, 100);
	} else {
		HAL_UART_Transmit(huart_debug,
				(uint8_t*) "Upload Response Timeout/Fail.\r\n", 31, 100);
		// Debug Dump
		for (int d = 0; d < 10; d++) {
			sprintf(msg, "%02X ", rx_small[d]);
			HAL_UART_Transmit(huart_debug, (uint8_t*) msg, 3, 50);
		}
	}
}
