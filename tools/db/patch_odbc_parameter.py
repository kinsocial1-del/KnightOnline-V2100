"""Rewrite OdbcParameter's constructor (stdlib only, no C++ escaping games).

The constructor used to switch on the requested SQL type but assign the C/SQL
type in the wrong direction: every scalar got a zero SQL type ("Invalid
precision value") and every character/binary parameter lost its own type.
"""
import io
import os

PATH = os.path.join('Server', 'shared', 'database', 'OdbcParameter.cpp')

HEAD = ('OdbcParameter::OdbcParameter(SQLSMALLINT parameterType, SQLSMALLINT dataType, '
        'SQLPOINTER parameterAddress, SQLLEN maxLength /*= 1*/)')

BODY = r'''OdbcParameter::OdbcParameter(SQLSMALLINT parameterType, SQLSMALLINT dataType, SQLPOINTER parameterAddress, SQLLEN maxLength /*= 1*/)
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
}
'''


def main():
    with io.open(PATH, 'rb') as f:
        raw = f.read().decode('utf-8')
    start = raw.index(HEAD)
    prefix = raw[:start]
    # Keep the leading #include lines, drop everything from the old constructor on.
    new = prefix + BODY.replace('\n', '\r\n')
    with io.open(PATH, 'wb') as f:
        f.write(new.encode('utf-8'))
    print('rewrote', PATH, 'constructor')


if __name__ == '__main__':
    main()
