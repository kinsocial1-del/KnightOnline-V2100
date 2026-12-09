#include "stdafx.h"
#include "OdbcConnection.h"

OdbcParameter::OdbcParameter(SQLSMALLINT parameterType, SQLSMALLINT dataType, SQLPOINTER parameterAddress, SQLLEN maxLength /*= 1*/)
	: m_parameterType(parameterType), m_cDataType(0), m_parameterAddress(parameterAddress),
	m_dataTypeLength(0), m_pCBValue(SQL_NTS), m_dataType(0)
{
	switch (dataType)
	{
	case SQL_CHAR:
	case SQL_VARCHAR:
	case SQL_BINARY:
		// Character and binary data keep the SQL type the caller asked for:
		// SQL_CHAR lets the server trim/pad, SQL_BINARY sends the bytes as-is.
		// The length sent is the SQL column size, never more than the caller's
		// buffer; the driver rejects a length above the column size with
		// "Invalid precision value".
		m_dataType = dataType;
		m_cDataType = (dataType == SQL_BINARY) ? SQL_C_BINARY : SQL_CHAR;
		m_bufferLength = maxLength;
		m_dataTypeLength = maxLength;
		if (m_dataType == SQL_BINARY)
			m_pCBValue = m_dataTypeLength;	// binary: SQLBindParameter requires a length
		break;

	case SQL_C_STINYINT:
	case SQL_C_UTINYINT:
		m_cDataType = dataType;
		m_dataType = SQL_TINYINT;
		m_dataTypeLength = 1;
		break;

	case SQL_C_SSHORT:
	case SQL_C_USHORT:
		m_cDataType = dataType;
		m_dataType = SQL_SMALLINT;
		m_dataTypeLength = 2;
		break;

	case SQL_C_SLONG:
	case SQL_C_ULONG:
		m_cDataType = dataType;
		m_dataType = SQL_INTEGER;
		m_dataTypeLength = 4;
		break;

	case SQL_C_SBIGINT:
	case SQL_C_UBIGINT:
		m_cDataType = dataType;
		m_dataType = SQL_BIGINT;
		m_dataTypeLength = 8;
		break;

	case SQL_C_FLOAT:
		m_cDataType = dataType;
		m_dataType = SQL_FLOAT;
		m_dataTypeLength = 4;
		break;

	case SQL_C_DOUBLE:
		m_cDataType = dataType;
		m_dataType = SQL_DOUBLE;
		m_dataTypeLength = 8;
		break;

	default: // unknown, default to integer
		m_cDataType = SQL_C_SLONG;
		m_dataType = SQL_INTEGER;
		m_dataTypeLength = 4;
		break;
	}

	// A parameter can never declare a size of 0: the driver answers that with
	// HY104 "Invalid precision value" (an empty string used to be bound that
	// way) and then the statement has one fewer usable parameter than it has
	// placeholders, which reports as "COUNT field incorrect".
	if (m_dataTypeLength < 1)
		m_dataTypeLength = 1;
}
