using System.Data.SQLite;

namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater.Impl;

internal sealed class TblAlarmEnlarger : AlarmStorageUpdater, IAlarmStorageUpdater
{
	private int _iCountLatchVariablesCurr;

	private int _iCountLatchVariablesMax;

	public EAlarmStorageVersions TargetVersion => EAlarmStorageVersions.Undefined;

	internal TblAlarmEnlarger(string stAlarmStorageFileName, int iCountLatchVariablesCurr, int iCountLatchVariablesMax)
		: base(stAlarmStorageFileName)
	{
		_iCountLatchVariablesCurr = iCountLatchVariablesCurr;
		_iCountLatchVariablesMax = iCountLatchVariablesMax;
	}

	private void TryToCreateNewTablesSince3_5_8_0(SQLiteConnection con)
	{
		try
		{
			AlarmStorageUpdater.ExecuteCommand(con, "CREATE TABLE TblVersion (Version INTEGER)");
			AlarmStorageUpdater.ExecuteCommand(con, "CREATE TABLE TblRootPages (type TEXT, name TEXT, tbl_name TEXT, rootpage INTEGER)");
			AlarmStorageUpdater.ExecuteCommand(con, "CREATE INDEX IdxRootpage ON TblRootPages (rootpage ASC)");
			AlarmStorageUpdater.ExecuteCommand(con, $"INSERT INTO TblVersion VALUES ({2})");
		}
		catch
		{
		}
	}

	public void PerformUpdate()
	{
		SQLiteConnection sQLiteConnection = null;
		try
		{
			sQLiteConnection = AlarmStorageUpdater.OpenConnection(_stAlarmStorageFileName);
			SQLiteCommand sQLiteCommand = new SQLiteCommand("pragma table_info(TblAlarm)", sQLiteConnection);
			SQLiteDataReader sQLiteDataReader = sQLiteCommand.ExecuteReader();
			_iCountLatchVariablesCurr = 0;
			if (sQLiteDataReader.HasRows)
			{
				while (sQLiteDataReader.Read())
				{
					if (sQLiteDataReader.GetString(sQLiteDataReader.GetOrdinal("name")).StartsWith("LValue"))
					{
						_iCountLatchVariablesCurr++;
					}
				}
			}
			sQLiteDataReader.Dispose();
			sQLiteCommand.Dispose();
			if (_iCountLatchVariablesCurr < _iCountLatchVariablesMax)
			{
				TryToCreateNewTablesSince3_5_8_0(sQLiteConnection);
				AlarmStorageUpdater.ExecuteCommand(sQLiteConnection, "CREATE TABLE TblAlarmCopy AS SELECT * FROM TblAlarm");
				AlarmStorageUpdater.ExecuteCommand(sQLiteConnection, "DROP TABLE TblAlarm");
				AlarmStorageUpdater.CreateTblAlarm(sQLiteConnection, _iCountLatchVariablesMax);
				AlarmStorageUpdater.InsertIntoTblAlarm(sQLiteConnection, _iCountLatchVariablesCurr);
				AlarmStorageUpdater.ExecuteCommand(sQLiteConnection, "DROP TABLE TblAlarmCopy");
				AlarmStorageUpdater.UpdateTblRootPages(sQLiteConnection);
			}
			sQLiteConnection = AlarmStorageUpdater.CloseConnection(sQLiteConnection);
		}
		finally
		{
			sQLiteConnection = AlarmStorageUpdater.CloseConnection(sQLiteConnection);
		}
	}
}
