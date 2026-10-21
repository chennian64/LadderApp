using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.TargetSettings;
using _3S.CoDeSys.DeviceObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmStorage.SyncDownload;

internal static class DownloadTransferHelper
{
	internal const string PATH_PLACEHOLDER = "$PlcLogic$/$alarms$";

	internal static readonly Version RTS_VERSION_3580 = new Version("3.5.8.0");

	internal static bool SupportsSynchronizedFileTransfer(Guid guidDeviceObject)
	{
		return GetRtsVersionFromDevdesc(guidDeviceObject) >= RTS_VERSION_3580;
	}

	internal static Version GetRtsVersionFromDevdesc(Guid guidDeviceObject)
	{
		Version result = new Version("0.0.0.0");
		try
		{
			IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
			if (primaryProject != null)
			{
				int handle = primaryProject.Handle;
				if (((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(handle, guidDeviceObject))
				{
					IObject @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(handle, guidDeviceObject).Object;
					IDeviceObject val = (IDeviceObject)(object)((@object is IDeviceObject) ? @object : null);
					if (val != null)
					{
						ITargetSettings targetSettingsById = APEnvironment.TargetSettingsMgr.Settings.GetTargetSettingsById(val.DeviceIdentification);
						result = new Version(LocalTargetSettings.RuntimeVersion.GetStringValue(targetSettingsById));
					}
				}
			}
		}
		catch
		{
		}
		return result;
	}
}
