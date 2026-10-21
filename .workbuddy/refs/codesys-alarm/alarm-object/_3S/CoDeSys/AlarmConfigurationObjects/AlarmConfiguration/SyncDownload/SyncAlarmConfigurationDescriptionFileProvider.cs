using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmConfiguration.SyncDownload;

[TypeGuid("{97CD240C-9B31-4EF0-AE43-71714DCD08CB}")]
internal sealed class SyncAlarmConfigurationDescriptionFileProvider : ISyncOnlineFileProvider2, ISyncOnlineFileProvider
{
	private Guid _guidApplication;

	private AlarmConfigurationDescriptionFile _alarmConfigurationDescriptionFile;

	public string Name => Strings.AlarmConfigurationDescriptionDownload_SyncProviderName;

	public bool IsVisible => false;

	public bool IsUpToDate(Guid guidDeviceObject)
	{
		return false;
	}

	public IList<ISyncOnlineFile> UpdateFileInformation(Guid guidDeviceObject)
	{
		if (!Guid.Empty.Equals(_guidApplication) && _alarmConfigurationDescriptionFile != null)
		{
			return new LList<ISyncOnlineFile> { (ISyncOnlineFile)(object)new SyncAlarmConfigurationDescriptionFile((ISyncOnlineFileProvider)(object)this, guidDeviceObject, _guidApplication, _alarmConfigurationDescriptionFile) };
		}
		return null;
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing)
	{
		_guidApplication = guidApplication;
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (primaryProject != null)
		{
			int handle = primaryProject.Handle;
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, guidApplication);
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmConfigurationObject), guidApplication);
			if (1 == allObjects.Count && allObjects[0] is AlarmConfigurationObject alarmConfigurationObject)
			{
				string alarmConfigurationDescription = alarmConfigurationObject.GetAlarmConfigurationDescription();
				string stFilename = $"{metaObjectStub.Name}.AlarmConfiguration.xml";
				if (!string.IsNullOrEmpty(alarmConfigurationDescription))
				{
					_alarmConfigurationDescriptionFile = new AlarmConfigurationDescriptionFile(alarmConfigurationDescription, stFilename);
				}
			}
		}
		return _alarmConfigurationDescriptionFile != null;
	}

	public void CleanUpTransfer(Guid guidDeviceObject, Guid guidApplication)
	{
		_alarmConfigurationDescriptionFile = null;
	}

	public FileStream GetFileStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		return null;
	}

	public Stream GetStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		if (!(tag is AlarmConfigurationDescriptionFile { XmlContent: var xmlContent }))
		{
			return null;
		}
		return new MemoryStream(Encoding.UTF8.GetBytes(xmlContent));
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing, bool bIsOnlineChange)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		return PrepareTransfer(guidDeviceObject, guidApplication, timing);
	}
}
