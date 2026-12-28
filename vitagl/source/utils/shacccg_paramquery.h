
#ifndef _DOLCESDK_PSP2_SHACCCG_PARAMQUERY_H_
#define _DOLCESDK_PSP2_SHACCCG_PARAMQUERY_H_

#include <stdint.h>

#ifdef	__cplusplus
extern "C" {
#endif

typedef void const * SceShaccCgParameter;
typedef struct SceShaccCgCompileOutput SceShaccCgCompileOutput;

typedef enum SceShaccCgParameterClass {
	SCE_SHACCCG_PARAMETERCLASS_INVALID		= 0x00,
	SCE_SHACCCG_PARAMETERCLASS_SCALAR		= 0x01,
	SCE_SHACCCG_PARAMETERCLASS_VECTOR		= 0x02,
	SCE_SHACCCG_PARAMETERCLASS_MATRIX		= 0x03,
	SCE_SHACCCG_PARAMETERCLASS_STRUCT		= 0x04,
	SCE_SHACCCG_PARAMETERCLASS_ARRAY		= 0x05,
	SCE_SHACCCG_PARAMETERCLASS_SAMPLER		= 0x06,
	SCE_SHACCCG_PARAMETERCLASS_UNIFORMBLOCK	= 0x07
} SceShaccCgParameterClass;

typedef enum SceShaccCgParameterBaseType {
	SCE_SHACCCG_BASETYPE_INVALID		= 0x00,
	SCE_SHACCCG_BASETYPE_FLOAT			= 0x01,
	SCE_SHACCCG_BASETYPE_HALF			= 0x02,
	SCE_SHACCCG_BASETYPE_FIXED			= 0x03,
	SCE_SHACCCG_BASETYPE_BOOL			= 0x04,
	SCE_SHACCCG_BASETYPE_CHAR			= 0x05,
	SCE_SHACCCG_BASETYPE_UCHAR			= 0x06,
	SCE_SHACCCG_BASETYPE_SHORT			= 0x07,
	SCE_SHACCCG_BASETYPE_USHORT			= 0x08,
	SCE_SHACCCG_BASETYPE_INT			= 0x09,
	SCE_SHACCCG_BASETYPE_UINT			= 0x0a,
	SCE_SHACCCG_BASETYPE_SAMPLER1D		= 0x0b,
	SCE_SHACCCG_BASETYPE_ISAMPLER1D		= 0x0c,
	SCE_SHACCCG_BASETYPE_USAMPLER1D		= 0x0d,
	SCE_SHACCCG_BASETYPE_SAMPLER2D		= 0x0e,
	SCE_SHACCCG_BASETYPE_ISAMPLER2D		= 0x0f,
	SCE_SHACCCG_BASETYPE_USAMPLER2D		= 0x10,
	SCE_SHACCCG_BASETYPE_SAMPLERCUBE	= 0x11,
	SCE_SHACCCG_BASETYPE_ISAMPLERCUBE	= 0x12,
	SCE_SHACCCG_BASETYPE_USAMPLERCUBE	= 0x13,
	SCE_SHACCCG_BASETYPE_ARRAY			= 0x17,
	SCE_SHACCCG_BASETYPE_STRUCT			= 0x18,
	SCE_SHACCCG_BASETYPE_UNIFORMBLOCK	= 0x19
} SceShaccCgParameterBaseType;

typedef enum SceShaccCgParameterMemoryLayout
{
	SCE_SHACCCG_MEMORYLAYOUT_INVALID,
	SCE_SHACCCG_MEMORYLAYOUT_COLUMN_MAJOR,
	SCE_SHACCCG_MEMORYLAYOUT_ROW_MAJOR
} SceShaccCgParameterMemoryLayout;

typedef enum SceShaccCgParameterVariability
{
	SCE_SHACCCG_VARIABILITY_INVALID,
	SCE_SHACCCG_VARIABILITY_VARYING,
	SCE_SHACCCG_VARIABILITY_UNIFORM
} SceShaccCgParameterVariability;

typedef enum SceShaccCgParameterDirection
{
	SCE_SHACCCG_DIRECTION_INVALID,
	SCE_SHACCCG_DIRECTION_IN,
	SCE_SHACCCG_DIRECTION_OUT
} SceShaccCgParameterDirection;

SceShaccCgParameter sceShaccCgGetFirstParameter(
	SceShaccCgCompileOutput const* prog);

SceShaccCgParameter sceShaccCgGetNextParameter(
	SceShaccCgParameter param);

SceShaccCgParameter sceShaccCgGetParameterByName(
	SceShaccCgCompileOutput const* prog,
	char const *name);

const char * sceShaccCgGetParameterName(
	SceShaccCgParameter param);

const char * sceShaccCgGetParameterSemantic(
	SceShaccCgParameter param);

const char * sceShaccCgGetParameterUserType(
	SceShaccCgParameter param);

SceShaccCgParameterClass sceShaccCgGetParameterClass(
	SceShaccCgParameter param);

SceShaccCgParameterVariability sceShaccCgGetParameterVariability(
	SceShaccCgParameter param);

SceShaccCgParameterDirection sceShaccCgGetParameterDirection(
	SceShaccCgParameter param);

SceShaccCgParameterBaseType sceShaccCgGetParameterBaseType(
	SceShaccCgParameter param);

int32_t sceShaccCgIsParameterReferenced(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetParameterResourceIndex(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetParameterBufferIndex(
	SceShaccCgParameter param);

int32_t sceShaccCgIsParameterRegFormat(
	SceShaccCgParameter param);

SceShaccCgParameter sceShaccCgGetFirstStructParameter(
	SceShaccCgParameter param);

SceShaccCgParameter sceShaccCgGetFirstUniformBlockParameter(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetArraySize(
	SceShaccCgParameter param);

SceShaccCgParameter sceShaccCgGetArrayParameter(
	SceShaccCgParameter aparam,
	uint32_t index);

uint32_t sceShaccCgGetParameterVectorWidth(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetParameterColumns(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetParameterRows(
	SceShaccCgParameter param);

SceShaccCgParameterMemoryLayout sceShaccCgGetParameterMemoryLayout(
	SceShaccCgParameter param);

SceShaccCgParameter sceShaccCgGetRowParameter(
	SceShaccCgParameter param,
	uint32_t index);

uint32_t sceShaccCgGetSamplerQueryFormatWidth(
	SceShaccCgParameter param);

uint32_t sceShaccCgGetSamplerQueryFormatPrecisionCount(
	SceShaccCgParameter param);

SceShaccCgParameterBaseType sceShaccCgGetSamplerQueryFormatPrecision(
	SceShaccCgParameter param,
	uint32_t index);

#ifdef	__cplusplus
}
#endif

#endif
