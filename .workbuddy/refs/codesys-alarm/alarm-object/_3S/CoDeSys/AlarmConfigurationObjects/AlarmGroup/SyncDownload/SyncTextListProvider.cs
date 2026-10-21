using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmGroup.SyncDownload;

[TypeGuid("{F1359761-060E-45D9-9A29-820F12D5E23A}")]
internal sealed class SyncTextListProvider : ISyncOnlineFileProvider2, ISyncOnlineFileProvider
{
	private Guid _guidApplication;

	private ICollection<TextListFile> _textLists;

	public string Name => Strings.TextListDownload_SyncProviderName;

	public bool IsVisible => false;

	public bool IsUpToDate(Guid guidDeviceObject)
	{
		return false;
	}

	public IList<ISyncOnlineFile> UpdateFileInformation(Guid guidDeviceObject)
	{
		if (!Guid.Empty.Equals(_guidApplication) && _textLists != null)
		{
			LList<ISyncOnlineFile> lList = new LList<ISyncOnlineFile>();
			{
				foreach (TextListFile textList in _textLists)
				{
					lList.Add((ISyncOnlineFile)(object)new SyncTextList((ISyncOnlineFileProvider)(object)this, guidDeviceObject, _guidApplication, textList));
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
				Dictionary<string, ITextListObject> dictionary = new Dictionary<string, ITextListObject>();
				foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmGroupObject), alarmConfigurationObject.MetaObject.ObjectGuid))
				{
					IAlarmGroupObject val = (IAlarmGroupObject)(object)((allObject is IAlarmGroupObject) ? allObject : null);
					if (val == null)
					{
						continue;
					}
					try
					{
						ITextListObject textList = val.TextList;
						if (textList != null && !dictionary.ContainsKey(((IObject)textList).MetaObject.Name))
						{
							dictionary.Add(((IObject)textList).MetaObject.Name, textList);
						}
					}
					catch (TextListNotFoundException)
					{
					}
				}
				_textLists = new List<TextListFile>();
				foreach (ITextListObject value in dictionary.Values)
				{
					Stream stream = new ChunkedMemoryStream();
					StreamWriter streamWriter = null;
					streamWriter = ((!OptionsHelper.UseUnicodeStrings) ? new StreamWriter(stream, Encoding.Default) : new StreamWriter(stream, Encoding.Unicode));
					ITextListObject4 val3 = (ITextListObject4)(object)((value is ITextListObject4) ? value : null);
					if (val3 == null)
					{
						value.Dump((TextWriter)streamWriter);
					}
					else
					{
						val3.Dump((TextWriter)streamWriter, ';');
					}
					streamWriter.Flush();
					stream.Flush();
					string stFilename = $"{((IObject)value).MetaObject.Name.ToLowerInvariant()}.txt";
					_textLists.Add(new TextListFile(stream, stFilename));
				}
			}
		}
		return _textLists != null;
	}

	public void CleanUpTransfer(Guid guidDeviceObject, Guid guidApplication)
	{
		_textLists = null;
	}

	public FileStream GetFileStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		return null;
	}

	public Stream GetStream(Guid guidDeviceObject, Guid guidApplication, string stFileName, object tag)
	{
		if (!(tag is TextListFile textListFile))
		{
			return null;
		}
		return textListFile.FileContent;
	}

	public bool PrepareTransfer(Guid guidDeviceObject, Guid guidApplication, SyncOnlineFileTiming timing, bool bIsOnlineChange)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		return PrepareTransfer(guidDeviceObject, guidApplication, timing);
	}
}
