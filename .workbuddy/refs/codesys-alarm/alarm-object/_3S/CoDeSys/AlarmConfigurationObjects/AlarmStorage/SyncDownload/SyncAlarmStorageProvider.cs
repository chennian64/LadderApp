using System;
using System.Collections.Generic;
using System.IO;
using _3S.CoDeSys.AlarmConfigurationObjects.Download;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.RuntimeStorage;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmStorage.SyncDownload;

[TypeGuid("{32E6E82D-0590-4B89-95BA-2FAEDC892FA6}")]
internal sealed class SyncAlarmStorageProvider : ISyncOnlineFileProvider2, ISyncOnlineFileProvider
{
	private Guid _guidApplication;

	private IAlarmStorageDownload _download;

	public string Name => Strings.AlarmStorageDownload_SyncProviderName;

	public bool IsVisible => false;

	private string GetAlarmStorageSubdirecty()
	{
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Expected O, but got Unknown
		string result = null;
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (primaryProject != null)
		{
			int handle = primaryProject.Handle;
			List<IMetaObjectStub> allMetaObjectStubs = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllMetaObjectStubs(handle, typeof(IAlarmConfigurationObject), _guidApplication);
			if (1 == allMetaObjectStubs.Count)
			{
				List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmStorageObject), allMetaObjectStubs[0].ObjectGuid);
				if (1 == allObjects.Count && allObjects[0] is IDatabaseFileRuntimeStorage)
				{
					result = string.Empty;
					IDatabaseFileRuntimeStorage val = (IDatabaseFileRuntimeStorage)allObjects[0];
					if (!string.IsNullOrEmpty(val.SubDirectory))
					{
						result = val.SubDirectory;
					}
				}
			}
		}
		return result;
	}

	public bool IsUpToDate(Guid guidDeviceObject)
	{
		return false;
	}

	public IList<ISyncOnlineFile> UpdateFileInformation(Guid guidDeviceObject)
	{
		Version rtsVersionFromDevdesc = DownloadTransferHelper.GetRtsVersionFromDevdesc(guidDeviceObject);
		if (rtsVersionFromDevdesc >= DownloadTransferHelper.RTS_VERSION_3580 && !Guid.Empty.Equals(_guidApplication) && _download != null)
		{
			string alarmStorageSubdirecty = GetAlarmStorageSubdirecty();
			return new LList<ISyncOnlineFile> { (ISyncOnlineFile)(object)new SyncAlarmStorage((ISyncOnlineFileProvider)(object)this, guidDeviceObject, _guidApplication, rtsVersionFromDevdesc, alarmStorageSubdirecty, _download) };
		}
		return null;
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing)
	{
		_guidApplication = guidApplication;
		Version rtsVersionFromDevdesc = DownloadTransferHelper.GetRtsVersionFromDevdesc(guidDeviceObject);
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (rtsVersionFromDevdesc >= DownloadTransferHelper.RTS_VERSION_3580 && primaryProject != null)
		{
			int handle = primaryProject.Handle;
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, guidApplication);
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmConfigurationObject), guidApplication);
			if (1 == allObjects.Count)
			{
				List<IObject> allObjects2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IDatabaseFileAlarmStorageObject), allObjects[0].MetaObject.ObjectGuid);
				if (1 == allObjects2.Count && allObjects2[0] is DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject)
				{
					AlarmStorageDownloader alarmStorageDownloader = databaseFileAlarmStorageObject.CreateAlarmStorageDownloader("$PlcLogic$/$alarms$", metaObjectStub.Name, guidDeviceObject, handle);
					_download = alarmStorageDownloader.DetermineDownload();
				}
			}
		}
		return _download != null;
	}

	public void CleanUpTransfer(Guid guidDeviceObject, Guid guidApplication)
	{
		_download = null;
	}

	public FileStream GetFileStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		return null;
	}

	public Stream GetStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		if (!(tag is IAlarmStorageDownload alarmStorageDownload))
		{
			return null;
		}
		return alarmStorageDownload.GetFileStream();
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing, bool bIsOnlineChange)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		return PrepareTransfer(guidDeviceObject, guidApplication, timing);
	}
}
