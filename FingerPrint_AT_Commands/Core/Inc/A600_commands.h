/*
 * A600_commands.h
 *
 *  Created on: Nov 18, 2025
 *      Author: aratek
 */

#ifndef INC_A600_COMMANDS_H_
#define INC_A600_COMMANDS_H_

int _write(int file, char *ptr, int len);

uint8_t A600_Execute_Command(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug,
                             char* cmd_string, uint32_t timeout,
                             uint8_t* out_response_buffer, uint16_t buffer_size);

void Get_Image_Size(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Get_Finger_Status(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Get_FIRIMAGE(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t packet_code);

void Get_Feature(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);//Not work

void Get_Valid_Tempcount(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Get_User_Temp(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id);//Not worked

void Delete_AllUsers(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Get_Module(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Del_User(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id);

void UART_Flush_RX(UART_HandleTypeDef *huart);

void Get_Device_Info(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Set_BandRate(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t Mode);

void Get_Firm_Version(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

HAL_StatusTypeDef Enroll_New_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id);

HAL_StatusTypeDef Get_Enrolled_List(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t* out_list_buffer);

uint8_t is_id_used(uint8_t id, uint8_t* list_buffer);

int16_t find_first_free_id(uint8_t* list_buffer);

int myatoi(unsigned char* str);

HAL_StatusTypeDef Verify_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id);

HAL_StatusTypeDef Identify_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Get_Serial(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Led_Test(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Probe_Jpeg_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void JPEG_Compression_Ratio(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t mode);

void Get_FMRFIRIMAGE(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Capture_And_Get_ISO_Data(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

void Capture_And_Download_JPEG(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t packet_code);

void Capture_And_Get_Raw_Image(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t packet_code);

uint32_t Menu(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug);

uint8_t Delete_User_Helper(UART_HandleTypeDef *huart_module, uint8_t user_id);

void Download_ISO_Feature(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t target_user_id);

#endif /* INC_A600_COMMANDS_H_ */
