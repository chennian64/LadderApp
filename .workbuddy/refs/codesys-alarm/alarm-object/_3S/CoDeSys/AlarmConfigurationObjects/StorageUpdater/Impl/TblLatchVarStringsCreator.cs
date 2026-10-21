using System.Data.SQLite;

namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater.Impl;

internal sealed class TblLatchVarStringsCreator : AlarmStorageUpdater, IAlarmStorageUpdater
{
	public EAlarmStorageVersions TargetVersion => EAlarmStorageVersions.Version3_TblLatchVarStrings;

	internal TblLatchVarStringsCreator(string stAlarmStorageFileName)
		: base(stAlarmStorageFileName)
	{
	}

	public void PerformUpdate()
	{
		SQLiteConnection con = null;
		try
		{
			con = AlarmStorageUpdater.OpenConnection(_stAlarmStorageFileName);
			if (!AlarmStorageUpdater.ExistsTable(con, "TblLatchVarStrings"))
			{
				AlarmStorageUpdater.CreateTblLatchVarStrings(con);
				AlarmStorageUpdater.UpdateTblRootPages(con);
			}
		}
		finally
		{
			con = AlarmStorageUpdater.CloseConnection(con);
		}
	}
}
