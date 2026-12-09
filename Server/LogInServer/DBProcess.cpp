#include "stdafx.h"

bool CDBProcess::Connect(string & szDSN, string & szUser, string & szPass)
{
	if (!m_dbConnection.Connect(szDSN, szUser, szPass))
	{
		g_pMain->ReportSQLError(m_dbConnection.GetError());
		return false;
	}

	return true;
}

bool CDBProcess::LoadVersionList()
{
	unique_ptr<OdbcCommand> dbCommand(m_dbConnection.CreateCommand());
	if (dbCommand.get() == nullptr)
		return false;

	if (!dbCommand->Execute(_T("SELECT sVersion, sHistoryVersion, strFilename FROM VERSION")))
	{
		g_pMain->ReportSQLError(m_dbConnection.GetError());
		return false;
	}

	if (dbCommand->hasData())
	{
		g_pMain->m_sLastVersion = 0;
		do
		{
			_VERSION_INFO *pVersion = new _VERSION_INFO();

			dbCommand->FetchUInt16(1, pVersion->sVersion);
			dbCommand->FetchUInt16(2, pVersion->sHistoryVersion);
			dbCommand->FetchString(3, pVersion->strFilename);

			auto inserted = g_pMain->m_VersionList.insert(make_pair(pVersion->strFilename, pVersion));
			if (!inserted.second)
			{
				delete pVersion;
				pVersion = inserted.first->second;
			}

			if (g_pMain->m_sLastVersion < pVersion->sVersion)
				g_pMain->m_sLastVersion = pVersion->sVersion;

		} while (dbCommand->MoveNext());
	}

	return true;
}

bool CDBProcess::LoadUserCountList()
{
	unique_ptr<OdbcCommand> dbCommand(m_dbConnection.CreateCommand());
	if (dbCommand.get() == nullptr)
		return false;

	if (!dbCommand->Execute(_T("SELECT serverid, zone1_count, zone2_count, zone3_count FROM CONCURRENT")))
	{
		g_pMain->ReportSQLError(m_dbConnection.GetError());
		return false;
	}

	if (dbCommand->hasData())
	{
		do
		{
			uint16_t zone_1 = 0, zone_2 = 0, zone_3 = 0; uint8_t serverID = 0;
			dbCommand->FetchByte(1, serverID);
			dbCommand->FetchUInt16(2, zone_1);
			dbCommand->FetchUInt16(3, zone_2);
			dbCommand->FetchUInt16(4, zone_3);

			if ((uint8_t)(serverID - 1) < g_pMain->m_ServerList.size())
				g_pMain->m_ServerList[serverID - 1]->sUserCount = zone_1 + zone_2 + zone_3;
		} while (dbCommand->MoveNext());
	}

	return true;
}

uint16_t CDBProcess::AccountLogin(string & strAccountID, string & strPasswd)
{
	// ACCOUNT_LOGIN(account, password) has no output parameters: it reports its
	// result through the procedure return value -- 1 = authenticated, 3 = wrong
	// password, 4 = banned -- and those codes are exactly the ones the client
	// understands (see LoginSession::HandleLogin), so they pass straight through.
	//
	// The return placeholder has to be bound first. Calling the procedure as
	// {CALL ACCOUNT_LOGIN(?, ?, ?)} made SQL Server reject every call with "too
	// many arguments"; the failure left result at its initial value, which the
	// old success test accepted, so any password (or none) logged in.
	int32_t result = -1;
	unique_ptr<OdbcCommand> dbCommand(m_dbConnection.CreateCommand());
	if (dbCommand.get() == nullptr)
		return 0x06; // AUTH_ERROR

	dbCommand->AddParameter(SQL_PARAM_OUTPUT, &result);
	dbCommand->AddParameter(SQL_PARAM_INPUT, strAccountID.c_str(), strAccountID.length());
	dbCommand->AddParameter(SQL_PARAM_INPUT, strPasswd.c_str(), strPasswd.length());

	if (!dbCommand->Execute(_T("{? = CALL ACCOUNT_LOGIN(?, ?)}")))
	{
		g_pMain->ReportSQLError(m_dbConnection.GetError());
		return 0x06; // AUTH_ERROR
	}

	switch (result)
	{
	case 1:	return 0x01; // AUTH_SUCCESS
	case 3:	return 0x03; // AUTH_INVALID (wrong password)
	case 4:	return 0x04; // AUTH_BANNED
	default: return 0x02; // AUTH_NOT_FOUND
	}
}

int16_t CDBProcess::AccountPremium(string & strAccountID)
{
	int16_t sHours = -1;
	return sHours;

	// NOTE: not sure what this would correspond to on 1298 server
	unique_ptr<OdbcCommand> dbCommand(m_dbConnection.CreateCommand());
	if (dbCommand.get() == nullptr)
		return sHours;
	
	dbCommand->AddParameter(SQL_PARAM_OUTPUT, &sHours);
	dbCommand->AddParameter(SQL_PARAM_INPUT, strAccountID.c_str(), strAccountID.length());

	if (!dbCommand->Execute(_T("{? = CALL ACCOUNT_PREMIUM(?)}")))
		g_pMain->ReportSQLError(m_dbConnection.GetError());

	return sHours;
}
