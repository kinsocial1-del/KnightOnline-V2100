/*
 * Standalone ODBC probe: binds UPDATE_USER_DATA the way DBAgent::UpdateUser
 * does, against each installed SQL Server driver, and reports the verdict so a
 * binding failure can be reproduced without the game server.
 *
 * Usage: odbc_bind_probe.exe "<driver>" [binaryAsVarbinary] [charAsVarchar]
 * The call runs inside a transaction that is always rolled back.
 */
#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *PARAM_NAME[46] = {
	"", "strCharID", "bNation", "bRace", "sClass", "nHair", "bRank", "bTitle", "bLevel",
	"bRebLevel", "iExp", "nLoyalty", "bFace", "bCity", "sClanID", "bFame", "sHp", "sMp",
	"sSp", "bStr", "bSta", "bDex", "bIntel", "bCha", "bAuthority", "sPoints", "nCoins",
	"bZone", "sBind", "iPosX", "iPosZ", "iPosY", "dwTime", "sQuestCount", "strSkill",
	"strItem", "strItemEx", "strSerial", "strQuest", "strQuestUse", "strRebStats",
	"nMannerPoint", "nLoyaltyMonthly", "strMemo", "sGenieTime", "strGenieOptions"
};

static void DumpDiag(SQLSMALLINT handleType, SQLHANDLE handle, const char *what)
{
	SQLSMALLINT i = 1;
	SQLCHAR state[6], msg[1024];
	SQLINTEGER native;
	SQLSMALLINT len;
	while (SQLGetDiagRecA(handleType, handle, i, state, &native, msg, sizeof(msg), &len) == SQL_SUCCESS
		|| SQLGetDiagRecA(handleType, handle, i, state, &native, msg, sizeof(msg), &len) == SQL_SUCCESS_WITH_INFO)
	{
		printf("  [%s] diag %d: %s native %d: %s\n", what, i, state, (int)native, msg);
		i++;
	}
}

/* One bound parameter description. (A plain struct keeps this a C++11 build.) */
struct P {
	SQLSMALLINT cType;
	SQLSMALLINT vType;
	SQLLEN colSize;
	SQLLEN bufLen;
	SQLLEN *ind;
	void *addr;
	int isStr;
};

int main(int argc, char **argv)
{
	const char *driver = argc > 1 ? argv[1] : "SQL Server";
	SQLSMALLINT binType = (argc > 2 && atoi(argv[2])) ? SQL_VARBINARY : SQL_BINARY;
	SQLSMALLINT chrType = (argc > 3 && atoi(argv[3])) ? SQL_VARCHAR : SQL_CHAR;

	SQLHENV env = SQL_NULL_HENV; SQLHDBC dbc = SQL_NULL_HDBC; SQLHSTMT stmt = SQL_NULL_HSTMT;
	SQLRETURN rc;
	/* Repro switches for the two ways this differs from the server bind path. */
	int zeroEmpty = argc > 4 ? atoi(argv[4]) : 0;
	int noCount = argc > 5 ? atoi(argv[5]) : 0;
	int ntsNumeric = argc > 6 ? atoi(argv[6]) : 0;

	printf("driver '%s', binary=%s, char=%s\n", driver,
		binType == SQL_VARBINARY ? "VARBINARY" : "BINARY", chrType == SQL_VARCHAR ? "VARCHAR" : "CHAR");

	SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env);
	SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (void *)SQL_OV_ODBC3, 0);
	SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc);

	char conn[512];
	sprintf_s(conn, sizeof(conn),
		"DRIVER={%s};SERVER=localhost\\SQLEXPRESS;UID=ko_user;PWD=Knight1!;DATABASE=KN_online;TrustServerCertificate=yes;",
		driver);
	rc = SQLDriverConnectA(dbc, NULL, (SQLCHAR *)conn, SQL_NTS, NULL, 0, NULL, SQL_DRIVER_NOPROMPT);
	if (!SQL_SUCCEEDED(rc))
	{
		DumpDiag(SQL_HANDLE_DBC, dbc, "connect");
		return 2;
	}

	SQLAllocHandle(SQL_HANDLE_STMT, dbc, &stmt);
	if (noCount)
	{
		/* OdbcCommand::Open() runs this on the same handle before binding. */
		SQLExecDirectA(stmt, (SQLCHAR *)"SET NOCOUNT ON", SQL_NTS);
	}

	/* Values the server sends for sdfsdf. */
	unsigned char nation = 1, race = 1, rank = 0, title = 0, level = 83, rebLevel = 1,
		face = 0, city = 0, fame = 0, stats[5] = { 80, 65, 50, 50, 50 }, authority = 1, zone = 21;
	short sClass = 106, clan = 0, hp = 100, mp = 100, sp = 100, points = 292, bind = -1, questCount = 0, genieTime = 0;
	int hair = 0, loyalty = 0, coins = 100000, manner = 0, monthly = 0;
	int x = 81700, z = 43500, y = 0;
	unsigned int dwTime = 0;
	long long exp = 101;
	char charID[22]; strcpy_s(charID, sizeof(charID), "sdfsdf");
	unsigned char skill[10] = { 0 };
	unsigned char items[592] = { 0 }, serials[592] = { 0 }, quests[600] = { 0 }, itemEx[584] = { 0 };
	unsigned char questUse[100] = { 0 }, rebStats[5] = { 0 };
	char memo[22] = { 0 }, genie[101] = { 0 };

	SQLLEN indCharID = 6, indSkill = 10, indItem = 592, indItemEx = 584, indSerial = 592, indQuest = 600,
		indQuestUse = 100, indRebStats = 5, indMemo = 0, indGenie = 0, indShort = 2, indByte = 1, indInt = 4, indExp = 8;
	SQLLEN binCol = binType == SQL_BINARY ? 1 : 0;	/* filled per parameter below */
	SQLSMALLINT chrCol = chrType;					/* SQL_CHAR or SQL_VARCHAR */

	P p[45];
	memset(p, 0, sizeof(p));
	int k = 0;
#define BYTE(v) do { p[k].cType = SQL_C_TINYINT; p[k].vType = SQL_TINYINT; p[k].colSize = 0; p[k].bufLen = 1; p[k].ind = &indByte; p[k].addr = (void *)&(v); p[k].isStr = 0; k++; } while (0)
#define SHORT(v) do { p[k].cType = SQL_C_SSHORT; p[k].vType = SQL_SMALLINT; p[k].colSize = 0; p[k].bufLen = 2; p[k].ind = &indShort; p[k].addr = (void *)&(v); p[k].isStr = 0; k++; } while (0)
#define INT(v, ct) do { p[k].cType = ct; p[k].vType = SQL_INTEGER; p[k].colSize = 0; p[k].bufLen = 4; p[k].ind = &indInt; p[k].addr = (void *)&(v); p[k].isStr = 0; k++; } while (0)
#define BIG(v) do { p[k].cType = SQL_C_SBIGINT; p[k].vType = SQL_BIGINT; p[k].colSize = 0; p[k].bufLen = 8; p[k].ind = &indExp; p[k].addr = (void *)&(v); p[k].isStr = 0; k++; } while (0)
#define STR(v, indname, col) do { p[k].cType = SQL_C_CHAR; p[k].vType = chrCol; p[k].colSize = chrType == SQL_CHAR ? (col) : 0; p[k].bufLen = sizeof(v); p[k].ind = &(indname); p[k].addr = (void *)(v); p[k].isStr = 1; k++; } while (0)
#define BIN(v, indname, col) do { p[k].cType = SQL_C_BINARY; p[k].vType = binType; p[k].colSize = binType == SQL_BINARY ? (col) : 0; p[k].bufLen = (col); p[k].ind = &(indname); p[k].addr = (void *)(v); p[k].isStr = 1; k++; } while (0)

	STR(charID, indCharID, 21);
	BYTE(nation); BYTE(race); SHORT(sClass); INT(hair, SQL_C_SLONG);
	BYTE(rank); BYTE(title); BYTE(level); BYTE(rebLevel);
	BIG(exp); INT(loyalty, SQL_C_SLONG); BYTE(face); BYTE(city);
	SHORT(clan); BYTE(fame); SHORT(hp); SHORT(mp); SHORT(sp);
	BYTE(stats[0]); BYTE(stats[1]); BYTE(stats[2]); BYTE(stats[3]); BYTE(stats[4]);
	BYTE(authority); SHORT(points); INT(coins, SQL_C_SLONG); BYTE(zone);
	SHORT(bind); INT(x, SQL_C_SLONG); INT(z, SQL_C_SLONG); INT(y, SQL_C_SLONG);
	INT(dwTime, SQL_C_ULONG); SHORT(questCount);
	STR(skill, indSkill, 10);
	BIN(items, indItem, 592); BIN(itemEx, indItemEx, 584); BIN(serials, indSerial, 592);
	BIN(quests, indQuest, 600); BIN(questUse, indQuestUse, 100); BIN(rebStats, indRebStats, 5);
	INT(manner, SQL_C_SLONG); INT(monthly, SQL_C_ULONG);
	STR(memo, indMemo, 21);
	SHORT(genieTime);
	STR(genie, indGenie, 100);
	if (zeroEmpty)
	{
		/* the server passes strlen(NULL-or-empty) == 0 for these two */
		SQLLEN nts = SQL_NTS;
		indMemo = nts; indGenie = nts;
		p[42].colSize = 0; p[42].bufLen = 0;
		p[44].colSize = 0; p[44].bufLen = 0;
	}
	if (ntsNumeric)
	{
		/* OdbcParameter leaves the indicator at SQL_NTS for every non-binary type. */
		static SQLLEN nts = SQL_NTS;
		for (int i = 0; i < k; i++)
			if (!p[i].isStr)
				p[i].ind = &nts;
	}
	(void)binCol;
	(void)k;

	int failed = 0;
	for (int i = 0; i < 45; i++)
	{
		rc = SQLBindParameter(stmt, i + 1, SQL_PARAM_INPUT, p[i].cType, p[i].vType,
			p[i].colSize, 0, p[i].addr, p[i].bufLen, p[i].ind);
		if (!SQL_SUCCEEDED(rc))
		{
			printf("  bind %d (%s) FAILED: cType %d vType %d col %d buf %d\n", i + 1, PARAM_NAME[i + 1],
				p[i].cType, p[i].vType, (int)p[i].colSize, (int)p[i].bufLen);
			DumpDiag(SQL_HANDLE_STMT, stmt, "bind");
			failed++;
		}
	}
	printf("binds failed: %d of 45\n", failed);

	SQLLEN processed = 0;
	SQLULEN status[1] = { 0 };
	SQLSetStmtAttr(stmt, SQL_ATTR_PARAMS_PROCESSED_PTR, &processed, SQL_IS_POINTER);
	SQLSetStmtAttr(stmt, SQL_ATTR_PARAM_STATUS_PTR, status, SQL_IS_POINTER);

	/* A failed bind still leaves the statement usable for the execute check. */
	SQLSetConnectAttr(dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);
	rc = SQLExecDirectA(stmt, (SQLCHAR *)"{CALL UPDATE_USER_DATA(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)}", SQL_NTS);
	printf("execute rc %d (%s), processed %d, status[0] %d\n", (int)rc,
		rc == SQL_SUCCESS ? "SUCCESS" : rc == SQL_SUCCESS_WITH_INFO ? "SUCCESS_WITH_INFO" : "FAILED",
		(int)processed, (int)status[0]);
	if (!SQL_SUCCEEDED(rc))
		DumpDiag(SQL_HANDLE_STMT, stmt, "execute");

	SQLEndTran(SQL_HANDLE_DBC, dbc, SQL_ROLLBACK);
	SQLFreeHandle(SQL_HANDLE_STMT, stmt);
	SQLDisconnect(dbc);
	SQLFreeHandle(SQL_HANDLE_DBC, dbc);
	SQLFreeHandle(SQL_HANDLE_ENV, env);
	return SQL_SUCCEEDED(rc) ? 0 : 1;
}
