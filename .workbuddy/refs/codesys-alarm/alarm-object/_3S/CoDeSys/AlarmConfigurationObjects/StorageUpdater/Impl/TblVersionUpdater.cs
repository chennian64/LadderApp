using System.Data.SQLite;

namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater.Impl;

internal sealed class TblVersionUpdater : AlarmStorageUpdater, IAlarmStorageUpdater
{
	public EAlarmStorageVersions TargetVersion => EAlarmStorageVersions.Undefined;

	internal TblVersionUpdater(string stAlarmStorageFileName)
		: base(stAlarmStorageFileName)
	{
	}

	public void PerformUpdate()
	{
		SQLiteConnection con = null;
		try
		{
			con = AlarmStorageUpdater.OpenConnection(_stAlarmStorageFileName);
			AlarmStorageUpdater.ExecuteCommand(con, $"UPDATE TblVersion SET Version = {3}");
			AlarmStorageUpdater.UpdateTblRootPages(con);
		}
		finally
		{
			con = AlarmStorageUpdater.CloseConnection(con);
		}
	}
}
