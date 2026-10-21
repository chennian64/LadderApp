using System;
using System.Collections.Generic;
using System.IO;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.External;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.SyncDownload;

[TypeGuid("{518E2A7D-7456-4027-9585-DE9E2228AF44}")]
internal sealed class SyncImageProvider : ISyncOnlineFileProvider2, ISyncOnlineFileProvider
{
	private static readonly Guid ImageSystemFolderGuid = new Guid("{5CE3DA45-DB07-42e7-A21C-A00FFF4ED8F6}");

	private Guid _guidApplication;

	private ICollection<ImageFile> _images;

	public string Name => Strings.ImageDownload_SyncProviderName;

	public bool IsVisible => false;

	public bool IsUpToDate(Guid guidDeviceObject)
	{
		return false;
	}

	public IList<ISyncOnlineFile> UpdateFileInformation(Guid guidDeviceObject)
	{
		if (!Guid.Empty.Equals(_guidApplication) && _images != null)
		{
			LList<ISyncOnlineFile> lList = new LList<ISyncOnlineFile>();
			{
				foreach (ImageFile image in _images)
				{
					lList.Add((ISyncOnlineFile)(object)new SyncImage((ISyncOnlineFileProvider)(object)this, guidDeviceObject, _guidApplication, image));
				}
				return lList;
			}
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
			((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, guidApplication);
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmConfigurationObject), guidApplication);
			if (1 == allObjects.Count && allObjects[0] is AlarmConfigurationObject alarmConfigurationObject)
			{
				new Dictionary<string, object>();
				ICollection<IReferencedImagePool> imagePoolsReferencedByDisplayOptions = alarmConfigurationObject.GetImagePoolsReferencedByDisplayOptions();
				_images = new List<ImageFile>();
				foreach (IReferencedImagePool item2 in imagePoolsReferencedByDisplayOptions)
				{
					IImagePoolObject imagePool = item2.ImagePool;
					foreach (ImagePoolItemDescription imagePoolItem in item2.ImagePoolItems)
					{
						IImagePoolItem item = imagePoolItem.Item;
						IFileReference fileReferenceByItem = GetFileReferenceByItem(item, ((IObject)imagePool).MetaObject.ProjectHandle, ((IObject)imagePool).MetaObject.ObjectGuid);
						if (fileReferenceByItem != null && item != null && item.FileID != null)
						{
							_images.Add(new ImageFile(fileReferenceByItem, item, imagePoolItem.ReferencingAlarmClass));
						}
					}
				}
			}
		}
		if (_images != null)
		{
			return 0 < _images.Count;
		}
		return false;
	}

	public void CleanUpTransfer(Guid guidDeviceObject, Guid guidApplication)
	{
		_images = null;
	}

	public FileStream GetFileStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		return null;
	}

	public Stream GetStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		Stream result = null;
		if (tag is ImageFile imageFile)
		{
			try
			{
				result = imageFile.FileContent;
			}
			catch (FileReferenceNotFoundException)
			{
				int iProjectHandle = 0;
				Guid gdObject = Guid.Empty;
				IAlarmClassObject referencingAlarmClass = imageFile.ReferencingAlarmClass;
				if (referencingAlarmClass != null)
				{
					iProjectHandle = ((IObject)referencingAlarmClass).MetaObject.ProjectHandle;
					gdObject = ((IObject)referencingAlarmClass).MetaObject.ObjectGuid;
				}
				AlarmManagementMessage alarmManagementMessage = new AlarmManagementMessage(string.Format(Strings.ReferencedImageNotFound_Error, imageFile.ImageID), iProjectHandle, gdObject, 0L, (Severity)2);
				APEnvironment.MessageStorage.AddMessage(AlarmManagementMessageCategory.Singleton, (IMessage)(object)alarmManagementMessage);
			}
		}
		return result;
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing, bool bIsOnlineChange)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		return PrepareTransfer(guidDeviceObject, guidApplication, timing);
	}

	private static IFileReference GetFileReferenceById(string stFileId, int nProjectHandle, Guid objectGuid)
	{
		IFileReference result = null;
		if (stFileId != null && 0 < stFileId.Length)
		{
			try
			{
				result = APEnvironment.Engine.FileReferenceManager.CreateExternalFile(stFileId, nProjectHandle, objectGuid, false, Guid.Empty, (string)null);
			}
			catch (Exception)
			{
				result = null;
			}
		}
		return result;
	}

	private static IFileReference GetFileReferenceByItem(IImagePoolItem item, int nProjectHandle, Guid objectGuid)
	{
		IFileReference val = null;
		if (item != null && item.FileID != null && 0 < item.FileID.Length)
		{
			val = GetFileReferenceById(item.FileID, nProjectHandle, objectGuid);
			if (val == null)
			{
				string[] array = item.FileID.Split('|');
				item.FileID = string.Concat(ImageSystemFolderGuid, "|", array[1]);
				val = GetFileReferenceById(item.FileID, nProjectHandle, objectGuid);
			}
		}
		return val;
	}
}
