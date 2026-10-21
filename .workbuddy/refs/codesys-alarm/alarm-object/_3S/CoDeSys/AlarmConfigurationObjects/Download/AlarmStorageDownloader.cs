using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Download;

internal sealed class AlarmStorageDownloader
{
	private string _stRootDirectory;

	private string _stAlarmStorageDirectory;

	private string _stApplication;

	private IOnlineDevice3 _onlineDevice;

	private IAlarmStorageDownload _downloadToPerform;

	private DatabaseFileAlarmStorageObject _databaseFileAlarmStorageObject;

	private int _iCountLatchVariables;

	private bool _bSupportsSynchronizedFileTransfer;

	private int? _iPageSize;

	private int CountLatchVariables
	{
		get
		{
			if (_iCountLatchVariables == 0)
			{
				foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_databaseFileAlarmStorageObject.MetaObject.ProjectHandle, typeof(IAlarmGroupObject), _databaseFileAlarmStorageObject.MetaObject.ParentObjectGuid))
				{
					IAlarmGroupObject val = (IAlarmGroupObject)(object)((allObject is IAlarmGroupObject) ? allObject : null);
					if (val == null)
					{
						continue;
					}
					IAlarm[] alarms = val.Alarms;
					if (alarms != null && alarms.Length != 0)
					{
						IAlarm obj = alarms[0];
						IAlarm3 val2 = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
						if (val2 == null)
						{
							_iCountLatchVariables = Math.Max(_iCountLatchVariables, 2);
						}
						else
						{
							_iCountLatchVariables = Math.Max(_iCountLatchVariables, val2.CountLatchVariables);
						}
					}
				}
			}
			return _iCountLatchVariables;
		}
	}

	private EAlarmStorageVersionsIncompatibleChanges NewestAlarmStorageFileVersion
	{
		get
		{
			EAlarmStorageVersionsIncompatibleChanges result = EAlarmStorageVersionsIncompatibleChanges.Version0_Initial;
			if (_iPageSize.HasValue && _iPageSize.HasValue)
			{
				result = EAlarmStorageVersionsIncompatibleChanges.Version1_PageSize;
			}
			return result;
		}
	}

	internal AlarmStorageDownloader(string stRootDirectory, string stOptionalSubdirectory, string stApplication, DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject, IOnlineDevice3 onlineDevice, bool bSupportsSynchronizedFileTransfer, int? iPageSize)
	{
		_stRootDirectory = stRootDirectory;
		_stAlarmStorageDirectory = stRootDirectory;
		if (!string.IsNullOrEmpty(stOptionalSubdirectory))
		{
			if (!string.IsNullOrEmpty(_stAlarmStorageDirectory))
			{
				_stAlarmStorageDirectory += "/";
			}
			_stAlarmStorageDirectory += stOptionalSubdirectory;
		}
		_stApplication = stApplication;
		_databaseFileAlarmStorageObject = databaseFileAlarmStorageObject;
		_onlineDevice = onlineDevice;
		_bSupportsSynchronizedFileTransfer = bSupportsSynchronizedFileTransfer;
		_iPageSize = iPageSize;
	}

	internal AlarmStorageDownloader(string stRootDirectory, string stOptionalSubdirectory, string stApplication, DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject, int? iPageSize)
		: this(stRootDirectory, stOptionalSubdirectory, stApplication, databaseFileAlarmStorageObject, null, bSupportsSynchronizedFileTransfer: true, iPageSize)
	{
	}

	internal InitialDownload CreateInitialDownload(string stAlarmStorageFileName)
	{
		return new InitialDownload(stAlarmStorageFileName, _stAlarmStorageDirectory, CountLatchVariables, _iPageSize);
	}

	internal void DownloadAlarmStorageFile()
	{
		DetermineDownload();
		if (_downloadToPerform == null)
		{
			return;
		}
		IProgressCallback val = null;
		try
		{
			val = APEnvironment.Engine.StartLengthyOperation();
			_downloadToPerform.Perform(_onlineDevice, val);
		}
		finally
		{
			if (val != null)
			{
				val.Finish();
			}
		}
	}

	internal IAlarmStorageDownload DetermineDownload()
	{
		_downloadToPerform = null;
		IDirectoryFunctionService val = _onlineDevice.CreateDirFunctionService();
		try
		{
			_onlineDevice.SharedConnect((object)val);
			try
			{
				CheckAlarmStorageFileExist(val);
			}
			catch
			{
				_onlineDevice.SharedDisconnect((object)val);
				throw;
			}
		}
		catch (Exception ex)
		{
			APEnvironment.MessageService.Error(ex.Message, string.Empty, (object[])null);
		}
		return _downloadToPerform;
	}

	private string CombineWithAlarmStorageDirectory(string stFilename)
	{
		if (!string.IsNullOrEmpty(_stAlarmStorageDirectory))
		{
			stFilename = ((!_stAlarmStorageDirectory.EndsWith("/") && !_stAlarmStorageDirectory.EndsWith("\\")) ? $"{_stAlarmStorageDirectory}/{stFilename}" : (_stAlarmStorageDirectory + stFilename));
		}
		return stFilename;
	}

	private void UploadAlarmStorageMetaDataFile(string stMetaDataFilename, out int iAlarmStorageVersion, out int iCountLatchVariablesTblAlarm)
	{
		iAlarmStorageVersion = 0;
		iCountLatchVariablesTblAlarm = 0;
		MemoryStream memoryStream = new MemoryStream();
		stMetaDataFilename = CombineWithAlarmStorageDirectory(stMetaDataFilename);
		IFileUpload val = ((IOnlineDevice2)_onlineDevice).CreateFileUpload((Stream)memoryStream, stMetaDataFilename);
		IAsyncResult asyncResult = val.BeginUpload(true, (AsyncCallback)null, (object)null);
		try
		{
			while (!asyncResult.IsCompleted)
			{
				Application.DoEvents();
				Thread.Sleep(100);
			}
		}
		finally
		{
			if (val != null)
			{
				val.EndUpload(asyncResult);
			}
		}
		memoryStream.Seek(0L, SeekOrigin.Begin);
		byte[] array = new byte[memoryStream.Length];
		memoryStream.Read(array, 0, (int)memoryStream.Length);
		bool flag = true;
		bool flag2 = true;
		for (int i = 0; i < array.Length; i++)
		{
			if (59 == array[i])
			{
				flag = false;
				flag2 = true;
			}
			else if (flag)
			{
				iAlarmStorageVersion = 10 * iAlarmStorageVersion + (array[i] - 48);
			}
			else if (flag2)
			{
				iCountLatchVariablesTblAlarm = 10 * iCountLatchVariablesTblAlarm + (array[i] - 48);
			}
		}
	}

	private string GetLocalFileName(string stFilenameOnPlc)
	{
		return $"{Path.GetTempPath()}\\{stFilenameOnPlc}";
	}

	private string UploadAlarmStorageFile(string stFilenameOnPlc, IProgressCallback cb)
	{
		//IL_007d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Expected I4, but got Unknown
		string localFileName = GetLocalFileName(stFilenameOnPlc);
		AuthFileStream authFileStream = new AuthFileStream(localFileName, FileMode.Create);
		long num = 0L;
		long num2 = -1L;
		long num3 = 0L;
		bool flag = true;
		stFilenameOnPlc = CombineWithAlarmStorageDirectory(stFilenameOnPlc);
		IFileUpload obj = ((IOnlineDevice2)_onlineDevice).CreateFileUpload((Stream)authFileStream, stFilenameOnPlc);
		IFileUpload2 val = (IFileUpload2)(object)((obj is IFileUpload2) ? obj : null);
		IFileUpload3 val2 = (IFileUpload3)(object)((val is IFileUpload3) ? val : null);
		if (val2 != null)
		{
			val2.SetHostPath(localFileName);
		}
		IAsyncResult asyncResult = ((IFileUpload)val).BeginUpload(true, (AsyncCallback)null, (object)null);
		try
		{
			cb.NextTask(stFilenameOnPlc, 1, string.Empty);
			UploadProgress val3 = default(UploadProgress);
			while (!asyncResult.AsyncWaitHandle.WaitOne(10, exitContext: false))
			{
				val.GetProgress(asyncResult, ref val3, ref num, ref num2);
				switch ((int)val3)
				{
				case 0:
					cb.TaskProgress(Strings.ReadingFileInfo, 0);
					break;
				case 1:
					cb.TaskProgress(string.Format(Strings.UploadAlarmStorageInitialize, stFilenameOnPlc), 0);
					break;
				case 2:
					if (flag)
					{
						cb.NextTask(stFilenameOnPlc, (int)num2, " bytes");
						flag = false;
					}
					cb.TaskProgress(string.Format(Strings.UploadAlarmStorageUpload, stFilenameOnPlc), (int)(num - num3));
					num3 = num;
					break;
				case 3:
					cb.TaskProgress(string.Format(Strings.UploadAlarmStorageFinish, stFilenameOnPlc), 0);
					break;
				}
				Application.DoEvents();
			}
		}
		catch (Exception ex)
		{
			asyncResult = null;
			throw ex;
		}
		finally
		{
			authFileStream?.Close();
		}
		((IFileUpload)val).EndUpload(asyncResult);
		return localFileName;
	}

	private bool ExistsAlarmStorageFileOnPlc(Dictionary<string, object> htAllFilesOnPlc, EAlarmStorageVersionsIncompatibleChanges eVersionOfIncompatibleChange, out string stAlarmStorageFileName, out string stAlarmStorageMetaDataFileName)
	{
		bool result = false;
		stAlarmStorageFileName = null;
		stAlarmStorageMetaDataFileName = null;
		object value = null;
		string alarmStorageFileName = _databaseFileAlarmStorageObject.GetAlarmStorageFileName(_stApplication, eVersionOfIncompatibleChange);
		if (htAllFilesOnPlc.TryGetValue(alarmStorageFileName, out value))
		{
			result = true;
			stAlarmStorageFileName = alarmStorageFileName;
			alarmStorageFileName = stAlarmStorageFileName + ".metadata";
			if (htAllFilesOnPlc.TryGetValue(alarmStorageFileName, out value))
			{
				stAlarmStorageMetaDataFileName = alarmStorageFileName;
			}
		}
		return result;
	}

	private bool ExistsAlarmStorageFileOnPlc(EAlarmStorageVersionsIncompatibleChanges eNewestAlarmStorageFileVersion, Dictionary<string, object> htAllFilesOnPlc, out string stAlarmStorageFileName, out string stAlarmStorageMetaDataFileName)
	{
		bool flag = false;
		stAlarmStorageFileName = null;
		stAlarmStorageMetaDataFileName = null;
		EAlarmStorageVersionsIncompatibleChanges eAlarmStorageVersionsIncompatibleChanges = eNewestAlarmStorageFileVersion;
		while (!flag && EAlarmStorageVersionsIncompatibleChanges.Version0_Initial <= eAlarmStorageVersionsIncompatibleChanges)
		{
			flag = ExistsAlarmStorageFileOnPlc(htAllFilesOnPlc, eAlarmStorageVersionsIncompatibleChanges, out stAlarmStorageFileName, out stAlarmStorageMetaDataFileName);
			if (!flag)
			{
				eAlarmStorageVersionsIncompatibleChanges--;
			}
		}
		return flag;
	}

	private void GetDirectoryEntriesCB(IAsyncResult asyncResult)
	{
		object asyncState = asyncResult.AsyncState;
		IDirectoryFunctionService val = (IDirectoryFunctionService)((asyncState is IDirectoryFunctionService) ? asyncState : null);
		IProgressCallback val2 = null;
		try
		{
			IDirInfo[] dirInfo = val.EndGetDirectoryInfo(asyncResult);
			if (!_databaseFileAlarmStorageObject.CheckSubdirectoryAndCreateIfNeeded(val, ref dirInfo, !_bSupportsSynchronizedFileTransfer, _stAlarmStorageDirectory))
			{
				return;
			}
			Dictionary<string, object> dictionary = new Dictionary<string, object>();
			if (dirInfo != null)
			{
				for (int i = 0; i < dirInfo.Length; i++)
				{
					try
					{
						if (dirInfo[i].Name != null && (dirInfo[i].Name.EndsWith(".sqlite") || dirInfo[i].Name.EndsWith(".sqlite.metadata")))
						{
							dictionary.Add(dirInfo[i].Name, null);
						}
					}
					catch (ArgumentException)
					{
					}
				}
			}
			val2 = APEnvironment.Engine.StartLengthyOperation();
			bool flag = false;
			bool flag2 = false;
			string text = null;
			int countLatchVariables = CountLatchVariables;
			EAlarmStorageVersionsIncompatibleChanges newestAlarmStorageFileVersion = NewestAlarmStorageFileVersion;
			string stAlarmStorageFileName = null;
			string stAlarmStorageMetaDataFileName = null;
			if (ExistsAlarmStorageFileOnPlc(newestAlarmStorageFileVersion, dictionary, out stAlarmStorageFileName, out stAlarmStorageMetaDataFileName))
			{
				int iCountLatchVariablesTblAlarm = 0;
				EAlarmStorageVersions eAlarmStorageVersions = EAlarmStorageVersions.Version2_TblRootPages;
				if (!string.IsNullOrEmpty(stAlarmStorageMetaDataFileName))
				{
					int iAlarmStorageVersion = 0;
					UploadAlarmStorageMetaDataFile(stAlarmStorageMetaDataFileName, out iAlarmStorageVersion, out iCountLatchVariablesTblAlarm);
					eAlarmStorageVersions = (EAlarmStorageVersions)iAlarmStorageVersion;
				}
				else
				{
					eAlarmStorageVersions = EAlarmStorageVersions.Version1_Initial;
					iCountLatchVariablesTblAlarm = 2;
				}
				text = GetLocalFileName(stAlarmStorageFileName);
				AlarmStorageUpdaterBundle alarmStorageUpdaterBundle = new AlarmStorageUpdaterBundle(text);
				if (iCountLatchVariablesTblAlarm < countLatchVariables)
				{
					alarmStorageUpdaterBundle.AddTblAlarmEnlarger(iCountLatchVariablesTblAlarm, countLatchVariables);
				}
				if (eAlarmStorageVersions < EAlarmStorageVersions.Version3_TblLatchVarStrings)
				{
					alarmStorageUpdaterBundle.Add(EAlarmStorageVersions.Version3_TblLatchVarStrings);
				}
				alarmStorageUpdaterBundle.AddMissingUpdaters(eAlarmStorageVersions);
				if (alarmStorageUpdaterBundle.ContainsUpdates)
				{
					alarmStorageUpdaterBundle.AddTblVersionUpdater();
					alarmStorageUpdaterBundle.SortUpdates();
					UploadAlarmStorageFile(stAlarmStorageFileName, val2);
					flag2 = true;
					foreach (IAlarmStorageUpdater update in alarmStorageUpdaterBundle.Updates)
					{
						try
						{
							if (flag2)
							{
								update.PerformUpdate();
							}
						}
						catch (Exception ex2)
						{
							flag2 = false;
							APEnvironment.MessageService.Error(ex2.Message, string.Empty, (object[])null);
						}
					}
				}
			}
			else
			{
				flag = true;
			}
			if (flag)
			{
				stAlarmStorageFileName = _databaseFileAlarmStorageObject.GetAlarmStorageFileName(_stApplication, _iPageSize);
				_downloadToPerform = new InitialDownload(stAlarmStorageFileName, _stAlarmStorageDirectory, countLatchVariables, _iPageSize);
			}
			else if (flag2)
			{
				_downloadToPerform = new UpdateDownload(text, stAlarmStorageFileName, _stAlarmStorageDirectory);
			}
		}
		catch (Exception ex3)
		{
			APEnvironment.MessageService.Error(ex3.Message, string.Empty, (object[])null);
		}
		finally
		{
			_onlineDevice.SharedDisconnect((object)val);
			if (val2 != null)
			{
				val2.Finish();
			}
		}
	}

	private void CheckAlarmStorageFileExist(IDirectoryFunctionService directoryFunctionService)
	{
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		IAsyncResult asyncResult = directoryFunctionService.BeginGetDirectoryInfos((AsyncCallback)null, (object)directoryFunctionService, _stRootDirectory, true);
		TimeSpan timeSpan = new TimeSpan(0, 0, 0, 10);
		DateTime now = DateTime.Now;
		while (!asyncResult.IsCompleted)
		{
			Application.DoEvents();
			if (now - DateTime.Now > timeSpan)
			{
				directoryFunctionService.CancelGetDirectoryInfo(asyncResult);
				throw new OnlineManagerException("Get directory infos failed!");
			}
		}
		GetDirectoryEntriesCB(asyncResult);
	}
}
