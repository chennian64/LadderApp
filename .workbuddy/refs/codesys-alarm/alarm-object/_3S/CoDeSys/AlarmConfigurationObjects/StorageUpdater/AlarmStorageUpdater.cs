using System.Data.SQLite;
using System.Text;

namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;

internal abstract class AlarmStorageUpdater
{
	internal const int ALARM_STORAGE_FILE_VERSION_CURRENT = 3;

	protected string _stAlarmStorageFileName;

	protected AlarmStorageUpdater(string stAlarmStorageFileName)
	{
		_stAlarmStorageFileName = stAlarmStorageFileName;
	}

	internal static void ExecuteCommand(SQLiteConnection con, string stCommand)
	{
		SQLiteCommand sQLiteCommand = con.CreateCommand();
		sQLiteCommand.CommandText = stCommand;
		sQLiteCommand.ExecuteNonQuery();
		sQLiteCommand.Dispose();
	}

	internal static bool ExistsTable(SQLiteConnection con, string stTable)
	{
		bool result = false;
		if (con != null && !string.IsNullOrEmpty(stTable))
		{
			using SQLiteCommand sQLiteCommand = new SQLiteCommand($"SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = '{stTable}'", con);
			using SQLiteDataReader sQLiteDataReader = sQLiteCommand.ExecuteReader();
			sQLiteDataReader.Read();
			result = 1 == sQLiteDataReader.GetInt32(0);
		}
		return result;
	}

	internal static SQLiteConnection OpenConnection(string stFileName)
	{
		SQLiteConnection sQLiteConnection = new SQLiteConnection();
		sQLiteConnection.ConnectionString = new SQLiteConnectionStringBuilder
		{
			DataSource = stFileName,
			SyncMode = SynchronizationModes.Full
		}.ConnectionString;
		sQLiteConnection.Open();
		return sQLiteConnection;
	}

	internal static SQLiteConnection CloseConnection(SQLiteConnection con)
	{
		if (con != null)
		{
			con.Close();
			con.Dispose();
			con = null;
		}
		return con;
	}

	internal static void CreateTblAlarm(SQLiteConnection con, int iCountLatchVariables)
	{
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append("CREATE TABLE TblAlarm (TSLast INTEGER, TSActive INTEGER, TSInactive INTEGER, TSAckn INTEGER, TValue NUMERIC, TType INTEGER ");
		for (int i = 0; i < iCountLatchVariables; i++)
		{
			stringBuilder.AppendFormat(", LValue{0} NUMERIC, LType{0} INTEGER", i + 1);
		}
		stringBuilder.Append(", GroupId INTEGER, AlarmId INTEGER, ClassId INTEGER, Priority INTEGER, State Integer)");
		ExecuteCommand(con, stringBuilder.ToString());
		ExecuteCommand(con, "CREATE INDEX IdxLast ON TblAlarm (TSLast DESC)");
		ExecuteCommand(con, "CREATE INDEX IdxGroupLast ON TblAlarm (GroupId ASC, TSLast DESC)");
		ExecuteCommand(con, "CREATE INDEX IdxClassLast ON TblAlarm (ClassId ASC, TSLast DESC)");
	}

	internal static void CreateTblLatchVarStrings(SQLiteConnection con)
	{
		ExecuteCommand(con, "CREATE TABLE TblLatchVarStrings (Value TEXT, Type INTEGER)");
		ExecuteCommand(con, "CREATE INDEX IdxLatchVarStrings ON TblLatchVarStrings (Value ASC)");
	}

	internal static void InsertIntoTblAlarm(SQLiteConnection con, int iCountLatchVariables)
	{
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append("TSLast, TSActive, TSInactive, TSAckn, TValue, TType ");
		for (int i = 0; i < iCountLatchVariables; i++)
		{
			stringBuilder.AppendFormat(", LValue{0}, LType{0}", i + 1);
		}
		stringBuilder.Append(", GroupId, AlarmId, ClassId, Priority, State");
		string arg = stringBuilder.ToString();
		ExecuteCommand(con, string.Format("INSERT INTO TblAlarm ({0}) SELECT {0} FROM TblAlarmCopy", arg));
	}

	internal static void CreateTblVersion(SQLiteConnection con)
	{
		ExecuteCommand(con, "CREATE TABLE TblVersion (Version INTEGER)");
		ExecuteCommand(con, $"INSERT INTO TblVersion VALUES ({3})");
	}

	internal static void UpdateTblRootPages(SQLiteConnection con)
	{
		ExecuteCommand(con, "DELETE FROM TblRootPages");
		ExecuteCommand(con, "INSERT INTO TblRootPages (type, name, tbl_name, rootpage) SELECT type, name, tbl_name, rootpage FROM sqlite_master");
	}

	internal static void SetPageSize(SQLiteConnection con, int? iPageSize)
	{
		if (iPageSize.HasValue)
		{
			ExecuteCommand(con, $"PRAGMA page_size = {iPageSize.Value}");
			ExecuteCommand(con, "VACUUM");
		}
	}
}
