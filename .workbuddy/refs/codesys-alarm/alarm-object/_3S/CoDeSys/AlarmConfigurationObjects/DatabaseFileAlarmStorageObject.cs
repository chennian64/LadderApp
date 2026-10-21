using System;
using System.Collections.Generic;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationObjects.AlarmStorage.SyncDownload;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Download;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Device;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.TargetSettings;
using _3S.CoDeSys.DeviceObject;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{5BD56248-46FC-4108-BE33-ED01AD87D070}")]
[StorageVersion("3.4.3.0")]
internal sealed class DatabaseFileAlarmStorageObject : AbstractAlarmStorageObject, ILanguageModelProvider3, ILanguageModelProvider2, ILanguageModelProvider
{
	private const uint FILE = 0u;

	private const uint DIRECTORY = 2u;

	[DefaultSerialization("LanguageModelData")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private DatabaseFileAlarmStorageLanguageModelData _databaseFileAlarmStorageLanguageModelData = new DatabaseFileAlarmStorageLanguageModelData();

	private IOnlineDevice3 _onlineDevice;

	public override Guid Namespace => Guids.ALARM_STORAGE_NAMESPACE;

	internal string MessageGuidPragma
	{
		get
		{
			Guid guid = Guid.Empty;
			if (_metaObject != null)
			{
				guid = _metaObject.ObjectGuid;
			}
			return $"{{nobp}}{{messageguid '{guid}'}}\n";
		}
	}

	public bool NeedsContextForLanguageModelProvision => false;

	internal DatabaseFileAlarmStorageLanguageModelData LanguageModelData => _databaseFileAlarmStorageLanguageModelData;

	internal string Subdirectory
	{
		get
		{
			string text = _stSubDirectory;
			if (text != null && (text.StartsWith("./") || text.StartsWith(".\\")))
			{
				text = text.Substring(2);
			}
			return text;
		}
	}

	public string GetLanguageModel2(out List<List<string>> codeTables)
	{
		codeTables = new List<List<string>>();
		return DoGetLanguageModel(codeTables);
	}

	public string GetLanguageModel()
	{
		return DoGetLanguageModel(null);
	}

	private string DoGetLanguageModel(List<List<string>> codeTables)
	{
		return new DatabaseFileAlarmStorageSTCodeGenerator(this).GetLanguageModel(codeTables);
	}

	internal AlarmStorageDownloader CreateAlarmStorageDownloader(string stParentDirectory, string stApplicationName, Guid gdDevice, int iProjectHandle)
	{
		ref IOnlineDevice3 onlineDevice = ref _onlineDevice;
		IOnlineDevice onlineDevice2 = ((IOnlineManager)APEnvironment.OnlineMgr).GetOnlineDevice(gdDevice);
		onlineDevice = (IOnlineDevice3)(object)((onlineDevice2 is IOnlineDevice3) ? onlineDevice2 : null);
		bool bSupportsSynchronizedFileTransfer = DownloadTransferHelper.SupportsSynchronizedFileTransfer(gdDevice);
		int? pageSize = GetPageSize(gdDevice, iProjectHandle);
		return new AlarmStorageDownloader(stParentDirectory, Subdirectory, stApplicationName, this, _onlineDevice, bSupportsSynchronizedFileTransfer, pageSize);
	}

	internal InitialDownload CreateInitialDownload(string stApplicationName, int? iPageSize)
	{
		string alarmStorageFileName = GetAlarmStorageFileName(stApplicationName, iPageSize);
		return new AlarmStorageDownloader(string.Empty, Subdirectory, stApplicationName, this, iPageSize).CreateInitialDownload(alarmStorageFileName);
	}

	internal void OnDuringDownload(OnlineEventArgs e)
	{
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_metaObject.ProjectHandle, e.GuidObject);
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(_metaObject.ProjectHandle, _metaObject.ObjectGuid, typeof(IDeviceObject));
		if (!DownloadTransferHelper.SupportsSynchronizedFileTransfer(val.ObjectGuid))
		{
			CreateAlarmStorageDownloader(string.Empty, objectToRead.Name, val.ObjectGuid, val.ProjectHandle).DownloadAlarmStorageFile();
		}
	}

	internal bool CheckSubdirectoryAndCreateIfNeeded(IDirectoryFunctionService directoryFunctionService, ref IDirInfo[] dirInfo, bool bCreateDirectoryIfNotExists, string stAlarmStorageDirectory)
	{
		//IL_012e: Unknown result type (might be due to invalid IL or missing references)
		bool flag = true;
		bool flag2 = false;
		int num = 0;
		if (dirInfo != null)
		{
			string subdirectory = Subdirectory;
			if (string.IsNullOrEmpty(subdirectory))
			{
				return true;
			}
			if (subdirectory.Contains("/") || subdirectory.Contains("\\"))
			{
				APEnvironment.MessageService.Error(Strings.NestedSubdirectory_Error, string.Empty, (object[])null);
				flag = false;
			}
			else if (subdirectory.Contains(".."))
			{
				APEnvironment.MessageService.Error(Strings.InvalidSubdirectoryName_Error, string.Empty, (object[])null);
				flag = false;
			}
			if (flag)
			{
				while (!flag2 && num < dirInfo.Length)
				{
					if (subdirectory.Equals(dirInfo[num].Name, StringComparison.OrdinalIgnoreCase))
					{
						flag2 = true;
					}
					else
					{
						num++;
					}
				}
			}
		}
		if (flag)
		{
			if (flag2)
			{
				switch (dirInfo[num].Flag)
				{
				case 0u:
					flag = false;
					APEnvironment.MessageService.Error(Strings.InvalidSubdirectory_Error, string.Empty, (object[])null);
					break;
				}
			}
			else if (bCreateDirectoryIfNotExists)
			{
				directoryFunctionService.CreateDirectory(Subdirectory);
			}
		}
		if (flag)
		{
			IAsyncResult asyncResult = directoryFunctionService.BeginGetDirectoryInfos((AsyncCallback)null, (object)directoryFunctionService, stAlarmStorageDirectory, true);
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
			dirInfo = directoryFunctionService.EndGetDirectoryInfo(asyncResult);
		}
		return flag;
	}

	internal static int? GetPageSize(Guid gdDevice, int iProjectHandle)
	{
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Expected O, but got Unknown
		int? result = null;
		IDeviceObject5 val = null;
		if (Guid.Empty != gdDevice)
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(iProjectHandle, gdDevice);
			if (objectToRead != null && objectToRead.Object is IDeviceObject5)
			{
				val = (IDeviceObject5)objectToRead.Object;
			}
		}
		IRegisteredTargetSetting pagesize = LocalTargetSettings.Pagesize;
		if (val != null && pagesize != null && CompilerVersions.GE_V35_11_10)
		{
			IDeviceIdentification deviceIdentificationNoSimulation = val.DeviceIdentificationNoSimulation;
			if (deviceIdentificationNoSimulation != null)
			{
				ITargetSettings targetSettingsById = APEnvironment.TargetSettingsMgr.Settings.GetTargetSettingsById(deviceIdentificationNoSimulation);
				ITargetSettings2 val2 = (ITargetSettings2)(object)((targetSettingsById is ITargetSettings2) ? targetSettingsById : null);
				if (val2 != null && val2.HasSetting(pagesize.Path))
				{
					int intValue = pagesize.GetIntValue((ITargetSettings)(object)val2);
					if (intValue != 0)
					{
						result = intValue;
					}
				}
			}
		}
		return result;
	}

	internal string GetAlarmStorageFileName(string stApplicationName, int? iPageSize)
	{
		EAlarmStorageVersionsIncompatibleChanges eVersionOfIncompatibleChange = EAlarmStorageVersionsIncompatibleChanges.Version0_Initial;
		if (iPageSize.HasValue && iPageSize.HasValue)
		{
			eVersionOfIncompatibleChange = EAlarmStorageVersionsIncompatibleChanges.Version1_PageSize;
		}
		return GetAlarmStorageFileName(stApplicationName, eVersionOfIncompatibleChange);
	}

	internal string GetAlarmStorageFileName(string stApplicationName, EAlarmStorageVersionsIncompatibleChanges eVersionOfIncompatibleChange)
	{
		string arg = string.Empty;
		if (eVersionOfIncompatibleChange != 0)
		{
			arg = $".{(int)eVersionOfIncompatibleChange}";
		}
		return $"{stApplicationName}.alarmstorage{arg}.sqlite";
	}
}
