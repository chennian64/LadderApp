using System;
using System.Data.SQLite;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Threading;
using _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Download;

[DebuggerDisplay("InitialDownload: -> {_stAlarmStorageFileName}")]
internal sealed class InitialDownload : UpdateDownload, IAlarmStorageDownload
{
	private int _iCountLatchVariables;

	private int? _iPageSize;

	internal InitialDownload(string stAlarmStorageFileName, string stSubdirectory, int iCountLatchVariables, int? iPageSize)
		: base(null, null, stSubdirectory)
	{
		_stAlarmStorageFileName = stAlarmStorageFileName;
		_iCountLatchVariables = iCountLatchVariables;
		_iPageSize = iPageSize;
	}

	internal void CreateLocalAlarmStorageFile(string stDirectory)
	{
		Stream manifestResourceStream = Assembly.GetAssembly(GetType()).GetManifestResourceStream("_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmStorage.sqlite");
		string text = $"{stDirectory}\\{_stAlarmStorageFileName}";
		SQLiteConnection con = null;
		try
		{
			using (AuthFileStream authFileStream = new AuthFileStream(text, FileMode.Create, FileAccess.Write))
			{
				int num = 0;
				byte[] buffer = new byte[4096];
				while ((num = manifestResourceStream.Read(buffer, 0, 4096)) != 0)
				{
					authFileStream.Write(buffer, 0, num);
				}
			}
			con = AlarmStorageUpdater.OpenConnection(text);
			AlarmStorageUpdater.CreateTblAlarm(con, _iCountLatchVariables);
			AlarmStorageUpdater.CreateTblVersion(con);
			AlarmStorageUpdater.CreateTblLatchVarStrings(con);
			if (_iPageSize.HasValue)
			{
				AlarmStorageUpdater.SetPageSize(con, _iPageSize);
			}
			AlarmStorageUpdater.UpdateTblRootPages(con);
			con = AlarmStorageUpdater.CloseConnection(con);
			Thread.Sleep(10);
			_stLocalFilePath = text;
			_stAlarmStorageFileName = _stAlarmStorageFileName;
		}
		catch (Exception ex)
		{
			APEnvironment.MessageService.Error(ex.Message, string.Empty, (object[])null);
		}
		finally
		{
			manifestResourceStream?.Close();
			con = AlarmStorageUpdater.CloseConnection(con);
		}
	}

	public override void Perform(IOnlineDevice3 onlineDevice, IProgressCallback cb)
	{
		CreateLocalAlarmStorageFile(Path.GetTempPath());
		base.Perform(onlineDevice, cb);
	}

	public override FileStream GetFileStream()
	{
		CreateLocalAlarmStorageFile(Path.GetTempPath());
		return base.GetFileStream();
	}
}
