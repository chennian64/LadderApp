#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Download;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.DeviceObject;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.TaskConfigUtilities;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.VisualElem;
using _3S.CoDeSys.VisualObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[SystemInterface("_3S.CoDeSys.AlarmConfigurationObjects.EventListener")]
[TypeGuid("{B49FD863-4A50-4526-ABC9-EF06BCB54677}")]
public class EventListener : IProjectStructureEventListenerManager, ISystemInstanceRequiresInitialization
{
	private bool _bEnableProjectStructureEvents = true;

	private IProjectStructure _projectStructure;

	public bool EnableProjectStructureEvents
	{
		get
		{
			return _bEnableProjectStructureEvents;
		}
		set
		{
			_bEnableProjectStructureEvents = value;
		}
	}

	public void OnAllSystemInstancesAvailable()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Expected O, but got Unknown
		//IL_0064: Unknown result type (might be due to invalid IL or missing references)
		//IL_006e: Expected O, but got Unknown
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Expected O, but got Unknown
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Expected O, but got Unknown
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Expected O, but got Unknown
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cb: Expected O, but got Unknown
		((IObjectManager)APEnvironment.ObjectMgr).ObjectAdding += new ObjectAddingEventHandler(OnObjectMgr_ObjectAdding);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectAdded += new ObjectEventHandler(ObjectMgr_ObjectAdded);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectRemoved += new ObjectRemovedEventHandler(ObjectMgr_ObjectRemoved);
		((IOnlineManager2)APEnvironment.OnlineMgr).DuringApplicationDownload += new DuringApplicationDownloadEventHandler(OnOnlineMgr_DuringApplicationDownload);
		APEnvironment.OnlineMgr.AfterOfflineBootApplication += new AfterOfflineBootApplicationEventHandler(OnOnlineMgr_AfterOfflineBootapplication);
		APEnvironment.Engine.Projects.PrimaryProjectSwitched += new PrimaryProjectSwitchedEventHandler(OnEngine_PrimaryProjectSwitched);
		((ICompilerVersionManager2)APEnvironment.CompilerVersionMgr).CompilerVersionChanged += new CompilerVersionChangedEventHandler(OnCompilerVersionChanged);
		((ICompilerVersionManager2)APEnvironment.CompilerVersionMgr).CompilerVersionChanging += new CompilerVersionChangingEventHandler(OnCompilerVersionChanging);
		((ILanguageModelManager)APEnvironment.LanguageModelMgr).BeforeCompile += new CompileEventHandler(OnLanguageModelMgr_BeforeCompile);
	}

	private void OnLanguageModelMgr_BeforeCompile(object sender, CompileEventArgs e)
	{
		if (!CompilerVersions.GE_V35_8)
		{
			return;
		}
		Debug.Assert(APEnvironment.Engine.Projects.PrimaryProject != null);
		if (!Guid.Empty.Equals(e.ApplicationGuid))
		{
			int handle = APEnvironment.Engine.Projects.PrimaryProject.Handle;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmConfigurationObject), e.ApplicationGuid);
			if (0 < allObjects.Count && allObjects[0] is AlarmConfigurationObject alarmConfigurationObject)
			{
				alarmConfigurationObject.PutLanguageModel();
			}
		}
	}

	private void OnCompilerVersionChanging(object sender, CompilerVersionChangingEventArgs args)
	{
		Debug.Assert(APEnvironment.Engine.Projects.PrimaryProject != null, "APEnvironment.Engine.Projects.PrimaryProject != null");
		new StorageProfileUpdater(APEnvironment.Engine.Projects.PrimaryProject.Handle).TryUpgradeIfNecessary(args);
	}

	private void OnCompilerVersionChanged(object sender, CompilerVersionChangedEventArgs args)
	{
		Version version = new Version(3, 5, 1, 0);
		if (((CompilerVersionEventArgsBase)args).NewCompilerVersion >= version && ((CompilerVersionEventArgsBase)args).PreviousCompilerVersion < version)
		{
			TouchAlarmgroups(version, Strings.AlarmInternalIds_Ambiguity_ResolutionFailed, delegate(AlarmGroupObject ago)
			{
				if (ago.DistributeInternalAlarmIDs())
				{
					string text2 = string.Format(Strings.AlarmInternalIds_Ambiguity_Resolved, ago.MetaObject.Name);
					AddAlarmGroupObjectWarning(text2, ago);
				}
			}, (AlarmGroupObject ago) => ago.ContainsAmbigousAlarmIDs());
		}
		Version version2 = new Version(3, 5, 8, 10);
		if (((CompilerVersionEventArgsBase)args).NewCompilerVersion >= version2 && ((CompilerVersionEventArgsBase)args).PreviousCompilerVersion < version2)
		{
			TouchAlarmgroups(version2, Strings.AlarmGroupInternalError_ResolutionFailed, null, (AlarmGroupObject ago) => true);
		}
		Version version3 = new Version(3, 5, 11, 0);
		if (!(((CompilerVersionEventArgsBase)args).NewCompilerVersion >= version3) || !(((CompilerVersionEventArgsBase)args).PreviousCompilerVersion < version3))
		{
			return;
		}
		TouchAlarmgroups(version3, Strings.AlarmInternalIds_0_ResolutionFailed, delegate(AlarmGroupObject ago)
		{
			if (ago.EliminateInternalAlarmIDs0())
			{
				string text = string.Format(Strings.AlarmInternalIds_0_Resolved, ago.MetaObject.Name);
				AddAlarmGroupObjectWarning(text, ago);
			}
		}, (AlarmGroupObject ago) => ago.ContainsAlarmID0());
	}

	private void TouchAlarmgroups(Version verForTouchAlarmGroups, string warningPattern, Action<AlarmGroupObject> optActionOnAlarmGroup, Predicate<AlarmGroupObject> warningCondition)
	{
		int handle = APEnvironment.Engine.Projects.PrimaryProject.Handle;
		Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(handle);
		foreach (Guid guid in allObjects)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, guid);
			if (!typeof(AlarmGroupObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				continue;
			}
			AlarmGroupObject modifiableAlarmGroup = GetModifiableAlarmGroup(metaObjectStub);
			if (modifiableAlarmGroup != null)
			{
				optActionOnAlarmGroup?.Invoke(modifiableAlarmGroup);
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(modifiableAlarmGroup.MetaObject, true, (object)null);
				continue;
			}
			modifiableAlarmGroup = (AlarmGroupObject)(object)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid).Object;
			if (warningCondition(modifiableAlarmGroup))
			{
				Version version = verForTouchAlarmGroups;
				version = ((ICompilerVersionManager3)APEnvironment.CompilerVersionMgr).MapFromInternalToOEM(verForTouchAlarmGroups);
				string text = string.Format(warningPattern, modifiableAlarmGroup.MetaObject.Name, version);
				AddAlarmGroupObjectWarning(text, modifiableAlarmGroup);
			}
		}
	}

	private void AddAlarmGroupObjectWarning(string text, AlarmGroupObject ago)
	{
		Debug.Assert(text != null, "text != null");
		Debug.Assert(ago != null, "ago != null");
		AlarmManagementMessage alarmManagementMessage = new AlarmManagementMessage(text, ago.MetaObject.ProjectHandle, ago.MetaObject.ObjectGuid, 0L, (Severity)4);
		APEnvironment.MessageStorage.AddMessage(AlarmManagementMessageCategory.Singleton, (IMessage)(object)alarmManagementMessage);
	}

	private AlarmGroupObject GetModifiableAlarmGroup(IMetaObjectStub mos)
	{
		Debug.Assert(mos != null, "mos != null");
		try
		{
			return (AlarmGroupObject)(object)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(mos.ProjectHandle, mos.ObjectGuid).Object;
		}
		catch
		{
			return null;
		}
	}

	private void OnEngine_PrimaryProjectSwitched(IProject oldProject, IProject newProject)
	{
		if (_projectStructure == null)
		{
			_projectStructure = ((IObjectManager8)APEnvironment.ObjectMgr).GetProjectStructure(newProject.Handle);
		}
		else
		{
			_projectStructure.Changed -= ProjectStructure_OnProjectChanged;
			_projectStructure = null;
		}
		if (_projectStructure != null)
		{
			_projectStructure.Changed += ProjectStructure_OnProjectChanged;
		}
	}

	private static bool IsIUpdateableGuidsImplementor(IPSNode psNode)
	{
		return typeof(IUpdateableGuids).IsAssignableFrom(psNode.ObjectType);
	}

	private void ProjectStructure_OnProjectChanged(object sender, PSChangedEventArgs e)
	{
		//IL_007c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0098: Unknown result type (might be due to invalid IL or missing references)
		//IL_009d: Invalid comparison between I4 and Unknown
		//IL_0183: Unknown result type (might be due to invalid IL or missing references)
		//IL_0188: Unknown result type (might be due to invalid IL or missing references)
		//IL_018a: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a5: Expected I4, but got Unknown
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (primaryProject != null)
		{
			IPSChange[] changes = e.Changes;
			foreach (IPSChange val in changes)
			{
				if ((int)val.Action == 0 && ((IPSAdd)val).PastedObject != null && IsIUpdateableGuidsImplementor(val.AffectedNode))
				{
					UpdateLanguageModelGuids(val.AffectedNode);
				}
			}
		}
		if (1 <= e.Changes.Length)
		{
			AddAdditionalAlarmConfigurationObjects(e.Changes);
			if ((int)e.Changes[0].Action == 0)
			{
				for (int j = 1; j < e.Changes.Length; j++)
				{
					if (4 != (int)e.Changes[j].Action || !typeof(IAlarmGroupObject).IsAssignableFrom(e.Changes[j].AffectedNode.ObjectType))
					{
						continue;
					}
					IMetaObject val2 = null;
					try
					{
						val2 = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(e.Changes[j].AffectedNode.ProjectHandle, e.Changes[j].AffectedNode.ObjectGuid);
					}
					catch
					{
					}
					if (val2 != null)
					{
						if (val2.Object is AlarmGroupObject alarmGroupObject)
						{
							alarmGroupObject.ReleaseAlarmClassReferences(e.Changes[j].AffectedNode.ProjectHandle);
						}
						((IObjectManager)APEnvironment.ObjectMgr).SetObject(val2, true, (object)null);
					}
				}
			}
		}
		if (!APEnvironment.EventListener.EnableProjectStructureEvents)
		{
			return;
		}
		for (int k = 0; k < e.Changes.Length; k++)
		{
			IPSNode affectedNode = e.Changes[k].AffectedNode;
			PSChangeAction action = e.Changes[k].Action;
			switch ((int)action)
			{
			case 0:
				ProjectStructure_OnProjectChanged_OnObjectAdded(affectedNode.ProjectHandle, affectedNode.ObjectGuid);
				break;
			case 1:
			{
				IPSNode parentNode = affectedNode.ParentNode;
				Guid parentObjectGuid = Guid.Empty;
				if (parentNode != null)
				{
					parentObjectGuid = parentNode.ObjectGuid;
				}
				ProjectStructure_OnProjectChanged_OnObjectRemoved(affectedNode.ObjectType, affectedNode.ProjectHandle, affectedNode.ObjectGuid, parentObjectGuid, affectedNode.GetName(false));
				break;
			}
			case 4:
				ProjectStructure_OnProjectChanged_OnObjectModified(affectedNode.ProjectHandle, affectedNode.ObjectGuid);
				break;
			}
		}
	}

	private void OnObjectMgr_ObjectAdding(object sender, ObjectAddingEventArgs e)
	{
		CreateOrInvalidateTextlist(e);
	}

	private void ObjectMgr_ObjectAdded(object sender, ObjectEventArgs e)
	{
		IMetaObjectStub val = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(e.ProjectHandle, e.ObjectGuid);
		if (typeof(IAlarmConfigurationObject).IsAssignableFrom(val.ObjectType))
		{
			val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(e.ProjectHandle, e.ObjectGuid, typeof(IApplicationObject));
			if (val != null)
			{
				Guid objectGuid = val.ObjectGuid;
				LibraryUtility.TryToInsertAlarmManagerLibrary(e.ProjectHandle, objectGuid);
				ITaskConfigUtilities val2 = APEnvironment.CreateTaskConfigUtilities();
				val2.Initialize(e.ProjectHandle, e.ObjectGuid);
				ITaskConfigUtilities2 val3 = (ITaskConfigUtilities2)(object)((val2 is ITaskConfigUtilities2) ? val2 : null);
				if (val3 == null)
				{
					val2.AddTask("AlarmManager.Alarm_Prg", "AlarmManagerTask", "alarmmanager", 50, false);
				}
				else
				{
					val3.AddTask("AlarmManager.Alarm_Prg", "AlarmManagerTask", "alarmmanager", 50, false, false);
				}
			}
		}
		if (val != null)
		{
			CheckVisuRelevantAlarmObjectChanged(val.ObjectType, e.ProjectHandle, e.ObjectGuid, e.ObjectGuid);
		}
	}

	private void ObjectMgr_ObjectRemoved(object sender, ObjectRemovedEventArgs e)
	{
		CheckVisuRelevantAlarmObjectChanged(((object)e.MetaObject.Object).GetType(), e.MetaObject.ProjectHandle, e.MetaObject.ObjectGuid, e.MetaObject.ParentObjectGuid);
	}

	private void OnOnlineMgr_DuringApplicationDownload(object sender, OnlineEventArgs e)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (e is OnlineDownloadEventArgs2 && ((OnlineDownloadEventArgs2)e).DownloadException != null)
		{
			return;
		}
		Debug.Assert(APEnvironment.Engine.Projects.PrimaryProject != null);
		Guid guidObject = e.GuidObject;
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(APEnvironment.Engine.Projects.PrimaryProject.Handle, typeof(IAlarmConfigurationObject), guidObject);
		if (1 != allObjects.Count)
		{
			return;
		}
		List<IObject> allObjects2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(allObjects[0].MetaObject.ProjectHandle, typeof(IDatabaseFileAlarmStorageObject), allObjects[0].MetaObject.ObjectGuid);
		if (allObjects2 == null)
		{
			return;
		}
		foreach (IObject item in allObjects2)
		{
			if (item is DatabaseFileAlarmStorageObject)
			{
				((DatabaseFileAlarmStorageObject)(object)item).OnDuringDownload(e);
			}
		}
	}

	private static void OnOnlineMgr_AfterOfflineBootapplication(object sender, OnlineEventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between I4 and Unknown
		OnlineEventArgs2 val = (OnlineEventArgs2)(object)((e is OnlineEventArgs2) ? e : null);
		if (val == null || 5 != (int)val.Cause)
		{
			return;
		}
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		if (primaryProject == null)
		{
			return;
		}
		int handle = primaryProject.Handle;
		Guid guidObject = e.GuidObject;
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, guidObject);
		if (!(val.Data is string text))
		{
			return;
		}
		List<IMetaObjectStub> allMetaObjectStubs = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllMetaObjectStubs(handle, typeof(IAlarmConfigurationObject), guidObject);
		if (1 != allMetaObjectStubs.Count)
		{
			return;
		}
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(IAlarmStorageObject), allMetaObjectStubs[0].ObjectGuid);
		if (1 == allObjects.Count && allObjects[0] is DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject)
		{
			int? iPageSize = null;
			IMetaObjectStub val2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(handle, metaObjectStub.ObjectGuid, typeof(IDeviceObject));
			if (val2 != null)
			{
				iPageSize = DatabaseFileAlarmStorageObject.GetPageSize(val2.ObjectGuid, val2.ProjectHandle);
			}
			InitialDownload initialDownload = databaseFileAlarmStorageObject.CreateInitialDownload(metaObjectStub.Name, iPageSize);
			string[] array = text.Split('\\');
			string[] array2 = new string[array.Length - 1];
			Array.Copy(array, array2, array.Length - 1);
			try
			{
				string stDirectory = CreateFoldersForOfflineBootApplication(CombinePath(array2), "PlcLogic\\alarms", databaseFileAlarmStorageObject.SubDirectory);
				initialDownload.CreateLocalAlarmStorageFile(stDirectory);
			}
			catch (Exception ex)
			{
				APEnvironment.MessageService.Error(ex.Message, string.Empty, (object[])null);
			}
		}
	}

	private static string CombinePath(params string[] stPaths)
	{
		StringBuilder stringBuilder = new StringBuilder();
		if (stPaths != null)
		{
			for (int i = 0; i < stPaths.Length; i++)
			{
				if (0 < i)
				{
					stringBuilder.Append("\\");
				}
				stringBuilder.Append(stPaths[i]);
			}
		}
		return stringBuilder.ToString();
	}

	private static string CreateFoldersForOfflineBootApplication(string stBootApplicationFolder, string stPlcLogicFolder, string stOptionalAlarmStorageFolder)
	{
		string text = Path.Combine(stBootApplicationFolder, stPlcLogicFolder);
		if (!string.IsNullOrEmpty(stOptionalAlarmStorageFolder))
		{
			text = Path.Combine(text, stOptionalAlarmStorageFolder);
		}
		Directory.CreateDirectory(text);
		return text;
	}

	private void AddAdditionalAlarmConfigurationObjects(IPSChange[] projectStructureChanges)
	{
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Invalid comparison between I4 and Unknown
		if (projectStructureChanges == null)
		{
			return;
		}
		bool flag = false;
		bool flag2 = false;
		bool flag3 = false;
		Guid gdAlarmConfiguration = Guid.Empty;
		int iProjectHandle = 0;
		for (int i = 0; i < projectStructureChanges.Length; i++)
		{
			if (typeof(IAlarmConfigurationObject).IsAssignableFrom(projectStructureChanges[i].AffectedNode.ObjectType))
			{
				if ((int)projectStructureChanges[i].Action == 0)
				{
					flag = true;
					gdAlarmConfiguration = projectStructureChanges[i].AffectedNode.ObjectGuid;
					iProjectHandle = projectStructureChanges[i].AffectedNode.ProjectHandle;
				}
				if (4 == (int)projectStructureChanges[i].Action)
				{
					flag2 = true;
				}
			}
			else if (typeof(IAlarmGroupObject).IsAssignableFrom(projectStructureChanges[i].AffectedNode.ObjectType) || typeof(IAlarmClassObject).IsAssignableFrom(projectStructureChanges[i].AffectedNode.ObjectType) || typeof(IAlarmStorageObject).IsAssignableFrom(projectStructureChanges[i].AffectedNode.ObjectType))
			{
				flag3 = true;
			}
		}
		if (flag && !flag2 && !flag3)
		{
			AddPredefinedAlarmClass(iProjectHandle, gdAlarmConfiguration, Strings.AlarmClassErrorDefault_Name, "Error", 10, (AcknowledgeMethod)3);
			AddPredefinedAlarmClass(iProjectHandle, gdAlarmConfiguration, Strings.AlarmClassWarningDefault_Name, "Warning", 30, (AcknowledgeMethod)2);
			AddPredefinedAlarmClass(iProjectHandle, gdAlarmConfiguration, Strings.AlarmClassInfoDefault_Name, "Info", 100, (AcknowledgeMethod)2);
			AddPredefinedObject<IDatabaseFileAlarmStorageObject>(iProjectHandle, (Func<IDatabaseFileAlarmStorageObject>)APEnvironment.CreateDatabaseFileAlarmStorageObject, gdAlarmConfiguration, Strings.AlarmStorageDefault_Name, "AlarmStorage");
		}
	}

	private void AddPredefinedAlarmClass(int iProjectHandle, Guid gdAlarmConfiguration, string stLocalizedName, string stDefaultName, byte byPriority, AcknowledgeMethod eAcknowledgeMethod)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		string text = stLocalizedName;
		if (AlarmConfigurationChildObject.IsValidObjectName(text))
		{
			text = stDefaultName;
		}
		IAlarmClassObject val = APEnvironment.CreateAlarmClassObject();
		val.Priority = byPriority;
		val.AcknowledgeMethod = eAcknowledgeMethod;
		((IObjectManager)APEnvironment.ObjectMgr).AddObject(iProjectHandle, gdAlarmConfiguration, Guid.NewGuid(), (IObject)(object)val, text, -1);
	}

	private void AddPredefinedObject<T>(int iProjectHandle, Func<T> creatorFunc, Guid gdAlarmConfiguration, string stLocalizedName, string stDefaultName) where T : IObject
	{
		string text = stLocalizedName;
		if (AlarmConfigurationChildObject.IsValidObjectName(text))
		{
			text = stDefaultName;
		}
		T val = creatorFunc();
		((IObjectManager)APEnvironment.ObjectMgr).AddObject(iProjectHandle, gdAlarmConfiguration, Guid.NewGuid(), (IObject)(object)val, text, -1);
	}

	private void UpdateLanguageModelGuids(IPSNode psNode)
	{
		IMetaObject objectToModify = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(psNode.ProjectHandle, psNode.ObjectGuid);
		if (objectToModify == null)
		{
			return;
		}
		bool flag = false;
		try
		{
			IObject @object = objectToModify.Object;
			IUpdateableGuids val = (IUpdateableGuids)(object)((@object is IUpdateableGuids) ? @object : null);
			if (val != null)
			{
				val.UpdateGuids();
				flag = true;
			}
		}
		finally
		{
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(objectToModify, flag, (object)null);
		}
	}

	private void CreateOrInvalidateTextlist(ObjectAddingEventArgs e)
	{
		if (!(e.Object is AlarmGroupObject alarmGroupObject))
		{
			return;
		}
		string name = e.Name;
		NameGuidReference nameGuidReference = alarmGroupObject.TextListReference;
		if (nameGuidReference == null)
		{
			ITextListObject val = APEnvironment.CreateTextListObject();
			Guid guid = Guid.NewGuid();
			int num = 0;
			bool flag = false;
			string text = null;
			while (!flag && num < 100)
			{
				try
				{
					text = name;
					if (num > 0)
					{
						text = $"{name}_{num}";
					}
					((IObjectManager)APEnvironment.ObjectMgr).AddObject(e.ProjectHandle, e.ParentObjectGuid, guid, (IObject)(object)val, text, -1);
					flag = true;
				}
				catch (ObjectNameNotUniqueException)
				{
					num++;
				}
			}
			nameGuidReference = new NameGuidReference(guid, text);
		}
		alarmGroupObject.TextListReference = nameGuidReference;
	}

	internal static void CheckVisuRelevantAlarmObjectChanged(Type objectType, int iProjectHandle, Guid objectGuid, Guid applObjectSearchingGuid)
	{
		//IL_0093: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b7: Expected O, but got Unknown
		//IL_014f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0156: Expected O, but got Unknown
		bool flag = typeof(IAlarmGroupObject).IsAssignableFrom(objectType);
		bool flag2 = typeof(IAlarmClassObject).IsAssignableFrom(objectType) && !typeof(IAlarmClassTemplateObject).IsAssignableFrom(objectType);
		if (!(flag || flag2))
		{
			return;
		}
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(iProjectHandle, applObjectSearchingGuid, typeof(IApplicationObject));
		if (val == null)
		{
			return;
		}
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iProjectHandle, typeof(IVisualObject), val.ObjectGuid);
		IAlarmTableComplexElementDelegate val2 = null;
		foreach (IObject item in allObjects)
		{
			IVisualObject val3 = (IVisualObject)item;
			bool flag3 = false;
			foreach (IVisualElem item2 in (IEnumerable)val3.VisualElemList)
			{
				IVisualElem val4 = item2;
				if (val4.TypeName.Equals("VisuFbElemAlarmTable", StringComparison.OrdinalIgnoreCase) || val4.TypeName.Equals("VisuFbElemAlarmBanner", StringComparison.OrdinalIgnoreCase))
				{
					if (val2 == null)
					{
						val2 = APEnvironment.CreateAlarmTableComplexElementDelegate();
					}
					val2.Initialize(val4);
					string value = null;
					if (flag)
					{
						value = val2.GetAlarmGroups();
					}
					else if (flag2)
					{
						value = val2.GetAlarmClasses();
					}
					flag3 = val2.GetAllValue().Equals(value);
					if (flag3)
					{
						break;
					}
				}
			}
			if (flag3 && item is ILanguageModelProvider)
			{
				ILanguageModelProvider val5 = (ILanguageModelProvider)item;
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).PutLanguageModel(val5, false);
			}
		}
	}

	private void DetermineAlarmClassInternalId(IMetaObjectStub mos)
	{
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(mos.ProjectHandle, mos.ObjectGuid);
		}
		catch (Exception)
		{
		}
		if (val != null)
		{
			if (val.Object is AlarmClassObject { InternalID: 0u } alarmClassObject && !Guid.Empty.Equals(mos.ParentObjectGuid))
			{
				AlarmConfigurationObject alarmConfigurationObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ParentObjectGuid).Object as AlarmConfigurationObject;
				Debug.Assert(alarmConfigurationObject != null, "Class AlarmClassObject needs an instance of AlarmConfigurationObject as parent object");
				IUniqueIdGenerator childElementUniqueIdGenerator = alarmConfigurationObject.GetChildElementUniqueIdGenerator();
				alarmClassObject.InternalID = (uint)childElementUniqueIdGenerator.GetNext(true);
			}
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
		}
	}

	private void DetermineAlarmGroupInternalId(IMetaObjectStub mos)
	{
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(mos.ProjectHandle, mos.ObjectGuid);
		}
		catch (Exception)
		{
		}
		if (val == null)
		{
			return;
		}
		if (val.Object is AlarmGroupObject alarmGroupObject)
		{
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mos.ProjectHandle, typeof(IAlarmGroupObject), mos.ParentObjectGuid);
			uint internalID = alarmGroupObject.InternalID;
			bool flag = false;
			foreach (IObject item in allObjects)
			{
				if (!item.MetaObject.ObjectGuid.Equals(mos.ObjectGuid) && item is AlarmGroupObject alarmGroupObject2 && internalID == alarmGroupObject2.InternalID)
				{
					flag = true;
				}
			}
			if (flag)
			{
				alarmGroupObject.InternalID = 0u;
			}
			if (alarmGroupObject.InternalID == 0)
			{
				AlarmConfigurationObject alarmConfigurationObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ParentObjectGuid).Object as AlarmConfigurationObject;
				Debug.Assert(alarmConfigurationObject != null, "Class AlarmGroupObject needs an instance of AlarmConfigurationObject as parent object");
				IUniqueIdGenerator childElementUniqueIdGenerator = alarmConfigurationObject.GetChildElementUniqueIdGenerator();
				alarmGroupObject.InternalID = (uint)childElementUniqueIdGenerator.GetNext(true);
			}
		}
		((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
	}

	private void SetAlarmConfigurationModified(int iProjectHandle, Guid gdAlarmConfiguration)
	{
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(iProjectHandle, gdAlarmConfiguration);
		}
		catch (Exception)
		{
		}
		if (val != null)
		{
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
		}
	}

	private void AssignTextListToAlarmGroupOnObjectAdded(IMetaObjectStub mos)
	{
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mos.ProjectHandle, typeof(IAlarmGroupObject), mos.ParentObjectGuid))
		{
			if (!(allObject is AlarmGroupObject alarmGroupObject))
			{
				continue;
			}
			bool flag = false;
			NameGuidReference textListReference = alarmGroupObject.TextListReference;
			if (textListReference != null)
			{
				try
				{
					((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(mos.ProjectHandle, textListReference.Guid);
					flag = true;
				}
				catch
				{
				}
			}
			if (!flag && alarmGroupObject.MetaObject != null && mos.Name.Equals(alarmGroupObject.MetaObject.Name))
			{
				alarmGroupObject.SetChanged();
			}
		}
	}

	private void AssignTextListToAlarmGroupOnObjectModified(IMetaObjectStub mos)
	{
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mos.ProjectHandle, typeof(IAlarmGroupObject), mos.ParentObjectGuid))
		{
			if (allObject is AlarmGroupObject { TextListReference: { } textListReference } alarmGroupObject)
			{
				if (mos.ObjectGuid.Equals(textListReference.Guid))
				{
					alarmGroupObject.TextList = null;
				}
				if (alarmGroupObject.MetaObject != null && alarmGroupObject.MetaObject.ObjectGuid.Equals(mos.ObjectGuid) && alarmGroupObject.MetaObject.ProjectHandle.Equals(mos.ProjectHandle))
				{
					alarmGroupObject.TextListReference = new NameGuidReference(textListReference.Guid, alarmGroupObject.MetaObject.Name);
					alarmGroupObject.TextList = null;
				}
			}
		}
	}

	private void UpateModifiedAlarmClassInAlarms(IMetaObjectStub mos)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Expected O, but got Unknown
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ObjectGuid);
		IAlarmClassObject val = (IAlarmClassObject)objectToRead.Object;
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mos.ProjectHandle, typeof(IAlarmGroupObject), mos.ParentObjectGuid))
		{
			if (!(allObject is AlarmGroupObject alarmGroupObject))
			{
				continue;
			}
			bool flag = false;
			IAlarm[] alarms = alarmGroupObject.Alarms;
			if (alarms != null)
			{
				for (int i = 0; i < alarms.Length; i++)
				{
					IAlarmClassObject val2 = null;
					try
					{
						val2 = alarms[i].GetAlarmClass(mos.ProjectHandle);
						if (val2 != null && ((IObject)val2).MetaObject != null && ((IObject)val).MetaObject.ObjectGuid.Equals(((IObject)val2).MetaObject.ObjectGuid))
						{
							if (APEnvironment.ObjectMgrUtilities.HaveSameParent(alarmGroupObject.MetaObject, objectToRead, typeof(IAlarmConfigurationObject)))
							{
								alarms[i].SetAlarmClass(val);
							}
							flag = true;
						}
					}
					catch (AlarmClassNotFoundException)
					{
					}
				}
			}
			if (flag)
			{
				alarmGroupObject.SetChanged();
			}
		}
	}

	private void InvalidateDeletedAlarmClassInAlarm(int iProjectHandle, Guid objectGuid, Guid parentObjectGuid)
	{
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iProjectHandle, typeof(IAlarmGroupObject), parentObjectGuid))
		{
			if (!(allObject is AlarmGroupObject { Alarms: { } alarms }))
			{
				continue;
			}
			for (int i = 0; i < alarms.Length; i++)
			{
				try
				{
					IAlarmClassObject alarmClass = alarms[i].GetAlarmClass(iProjectHandle);
					if (alarmClass != null && ((IObject)alarmClass).MetaObject.ObjectGuid.Equals(objectGuid) && ((IObject)alarmClass).MetaObject.ProjectHandle == iProjectHandle)
					{
						alarms[i].SetAlarmClass((IAlarmClassObject)null);
					}
				}
				catch (AlarmClassNotFoundException)
				{
					alarms[i].SetAlarmClass((IAlarmClassObject)null);
				}
			}
		}
	}

	private void InvalidateDeletedTextListInAlarm(int iProjectHandle, Guid parentObjectGuid)
	{
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iProjectHandle, typeof(IAlarmGroupObject), parentObjectGuid))
		{
			if (allObject is AlarmGroupObject alarmGroupObject)
			{
				alarmGroupObject.TextList = null;
			}
		}
	}

	private void ProjectStructure_OnProjectChanged_OnObjectAdded(int iProjectHandle, Guid objectGuid)
	{
		bool flag = false;
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(iProjectHandle, objectGuid);
		if (!typeof(IAlarmClassTemplateObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			if (typeof(IAlarmClassObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				flag = true;
				DetermineAlarmClassInternalId(metaObjectStub);
			}
			else if (typeof(IAlarmGroupObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				flag = true;
				DetermineAlarmGroupInternalId(metaObjectStub);
			}
			else if (typeof(IAlarmStorageObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				flag = true;
			}
			else if (typeof(ITextListObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				AssignTextListToAlarmGroupOnObjectAdded(metaObjectStub);
			}
		}
		if (flag)
		{
			SetAlarmConfigurationModified(iProjectHandle, metaObjectStub.ParentObjectGuid);
		}
	}

	private void ProjectStructure_OnProjectChanged_OnObjectModified(int nProjectHandle, Guid objectGuid)
	{
		bool flag = false;
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objectGuid);
		if (typeof(IAlarmClassObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			flag = true;
			UpateModifiedAlarmClassInAlarms(metaObjectStub);
		}
		else if (typeof(IAlarmGroupObject).IsAssignableFrom(metaObjectStub.ObjectType) || typeof(IAlarmStorageObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			flag = true;
		}
		else if (typeof(ITextListObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			AssignTextListToAlarmGroupOnObjectModified(metaObjectStub);
		}
		if (flag)
		{
			SetAlarmConfigurationModified(nProjectHandle, metaObjectStub.ParentObjectGuid);
		}
	}

	private void ProjectStructure_OnProjectChanged_OnObjectRemoved(Type objectType, int iProjectHandle, Guid objectGuid, Guid parentObjectGuid, string objectName)
	{
		bool flag = false;
		if (typeof(IAlarmClassObject).IsAssignableFrom(objectType))
		{
			flag = true;
			InvalidateDeletedAlarmClassInAlarm(iProjectHandle, objectGuid, parentObjectGuid);
		}
		else if (typeof(IAlarmGroupObject).IsAssignableFrom(objectType) || typeof(IAlarmStorageObject).IsAssignableFrom(objectType))
		{
			flag = true;
		}
		else if (typeof(ITextListObject).IsAssignableFrom(objectType))
		{
			InvalidateDeletedTextListInAlarm(iProjectHandle, parentObjectGuid);
		}
		if (flag)
		{
			SetAlarmConfigurationModified(iProjectHandle, parentObjectGuid);
		}
	}
}
