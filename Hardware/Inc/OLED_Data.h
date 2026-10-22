/*
 * OLED 字模与图像数据（Hardware 层）。
 *
 * 出处说明：**江协科技（jiangxiekeji.com）开源例程的数据文件**（见文件末尾版权声明）。
 *   里面的字模数组是取模软件生成的、不是手写的 ——
 *   **不要手工编辑数组内容**，要改字模请用取模软件重新生成后整段替换。
 *
 * 字符集：OLED_CHARSET_UTF8 与 OLED_CHARSET_GB2312 只能开一个
 *   （本工程用 UTF8，所以汉字索引是 5 字节）。
 *
 * 数据结构：
 *   · OLED_F8x16[]    ASCII 字模，8x16 点阵（本工程主用，一行正好 16 像素高）
 *   · OLED_F6x8[]     ASCII 字模，6x8 点阵（小字体）
 *   · OLED_CF16x16[]  汉字字模，每个汉字 16x16
 *   · Diode[]         自定义图像；按同样格式在下面加声明即可
 *
 * 数据格式：纵向 8 点为一个字节、高位在下；先从左到右，再从上到下。
 */

#ifndef __OLED_DATA_H
#define __OLED_DATA_H
#include "MyI2C.h"
#include <stdint.h>

/*字符集定义*/
/*以下两个宏定义只可解除其中一个的注释*/
#define OLED_CHARSET_UTF8			//定义字符集为UTF8
//#define OLED_CHARSET_GB2312		//定义字符集为GB2312

/*字模基本单元*/
typedef struct 
{
	
#ifdef OLED_CHARSET_UTF8			//定义字符集为UTF8
	char Index[5];					//汉字索引，空间为5字节
#endif
	
#ifdef OLED_CHARSET_GB2312			//定义字符集为GB2312
	char Index[3];					//汉字索引，空间为3字节
#endif
	
	uint8_t Data[32];				//字模数据
} ChineseCell_t;

/*ASCII字模数据声明*/
extern const uint8_t OLED_F8x16[][16];
extern const uint8_t OLED_F6x8[][6];

/*汉字字模数据声明*/
extern const ChineseCell_t OLED_CF16x16[];

/*图像数据声明*/
extern const uint8_t Diode[];
/*按照上面的格式，在这个位置加入新的图像数据声明*/
//...

#endif


/*****************江协科技|版权所有****************/
/*****************jiangxiekeji.com*****************/
