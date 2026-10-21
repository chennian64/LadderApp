using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{24DB3D30-991E-4330-9002-3D2815BBA445}")]
[StorageVersion("3.4.3.0")]
internal sealed class Alarm : GenericObject2, IAlarm3, IAlarm2, IAlarm, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, IHasExpression
{
	[DefaultSerialization("InternalID")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private uint _uiID;

	[DefaultSerialization("ID")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stID;

	[DefaultSerialization("ObservationType")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private IObservationType _observationType;

	[DefaultSerialization("AlarmClass")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private NameGuidReference _alarmClassReference;

	[DefaultSerialization("Deactivation")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stDeactivation;

	[DefaultSerialization("MinPendingTime")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stMinPendingTime;

	[DefaultSerialization("LatchVariable1")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stLatchVariable1;

	[DefaultSerialization("LatchVariable2")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stLatchVariable2;

	[DefaultSerialization("HigherPrioAlarm")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stHigherPrioAlarm;

	[DefaultSerialization("AdditionalLatchVariables")]
	[StorageVersion("3.5.8.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ArrayList _latchVariables;

	[DefaultSerialization("AdditionalMessageIDs")]
	[StorageVersion("3.5.8.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ArrayList _messages;

	private IAlarmClassObject _alarmClass;

	public uint InternalID
	{
		get
		{
			return _uiID;
		}
		set
		{
			_uiID = value;
		}
	}

	public string ID
	{
		get
		{
			return _stID;
		}
		set
		{
			_stID = value;
		}
	}

	public IObservationType ObservationType
	{
		get
		{
			return _observationType;
		}
		set
		{
			_observationType = value;
		}
	}

	public string Deactivation
	{
		get
		{
			return _stDeactivation;
		}
		set
		{
			_stDeactivation = value;
		}
	}

	public string MinPendingTime
	{
		get
		{
			return _stMinPendingTime;
		}
		set
		{
			_stMinPendingTime = value;
		}
	}

	public string LatchVariable1
	{
		get
		{
			return _stLatchVariable1;
		}
		set
		{
			_stLatchVariable1 = value;
		}
	}

	public string LatchVariable2
	{
		get
		{
			return _stLatchVariable2;
		}
		set
		{
			_stLatchVariable2 = value;
		}
	}

	public string HigherPrioAlarm
	{
		get
		{
			return _stHigherPrioAlarm;
		}
		set
		{
			_stHigherPrioAlarm = value;
		}
	}

	public int CountLatchVariables
	{
		get
		{
			int num = 2;
			if (_latchVariables != null)
			{
				num += _latchVariables.Count;
			}
			return num;
		}
	}

	public int CountMessages
	{
		get
		{
			int num = 1;
			if (_messages != null)
			{
				num += _messages.Count;
			}
			return num;
		}
	}

	internal NameGuidReference AlarmClassReference => _alarmClassReference;

	public Alarm()
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Expected O, but got Unknown
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
		_uiID = 0u;
	}

	private void OnObjectMgr_ObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0081: Expected O, but got Unknown
		if (_alarmClassReference == null || !e.ObjectGuid.Equals(_alarmClassReference.Guid))
		{
			return;
		}
		_alarmClass = null;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(e.ProjectHandle, _alarmClassReference.Guid, typeof(IAlarmConfigurationObject));
		if (val != null)
		{
			object @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(val.ProjectHandle, val.ObjectGuid).Object;
			if (@object is ILanguageModelProvider)
			{
				ILanguageModelProvider val2 = (ILanguageModelProvider)@object;
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).PutLanguageModel(val2, false);
			}
		}
	}

	private int GetEffectiveLatchVarIndex(int iWhichLatchVariable)
	{
		if (_latchVariables == null)
		{
			throw new ArgumentException();
		}
		if (iWhichLatchVariable < 3)
		{
			throw new ArgumentException();
		}
		int num = iWhichLatchVariable - 3;
		if (num > _latchVariables.Count)
		{
			throw new ArgumentException();
		}
		return num;
	}

	private int GetEffectiveMessageIndex(int iWhichMessage)
	{
		if (_messages == null)
		{
			throw new ArgumentException();
		}
		if (iWhichMessage < 2)
		{
			throw new ArgumentException();
		}
		int num = iWhichMessage - 2;
		if (num > _messages.Count)
		{
			throw new ArgumentException();
		}
		return num;
	}

	public IAlarmClassObject GetAlarmClass(int iProjectHandle)
	{
		//IL_00e6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e3: Expected O, but got Unknown
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Expected O, but got Unknown
		if ((_alarmClass == null && _alarmClassReference != null) || (_alarmClass != null && ((IObject)_alarmClass).MetaObject == null))
		{
			try
			{
				IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(iProjectHandle, _alarmClassReference.Guid);
				_alarmClass = (IAlarmClassObject)objectToRead.Object;
			}
			catch (InvalidObjectGuidException)
			{
				string name = _alarmClassReference.Name;
				List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iProjectHandle, typeof(IAlarmClassObject));
				bool flag = false;
				int num = 0;
				if (allObjects != null)
				{
					while (num < allObjects.Count && !flag)
					{
						IObject val = allObjects[num];
						if (val is IAlarmClassTemplateObject)
						{
							num++;
						}
						else if (string.Compare(val.MetaObject.Name, name, StringComparison.InvariantCultureIgnoreCase) == 0)
						{
							flag = true;
						}
						else
						{
							num++;
						}
					}
				}
				if (!flag)
				{
					throw new AlarmClassNotFoundException(name);
				}
				_alarmClass = (IAlarmClassObject)allObjects[num];
			}
		}
		return _alarmClass;
	}

	public void SetAlarmClass(IAlarmClassObject value)
	{
		_alarmClass = value;
		if (value != null)
		{
			_alarmClassReference = new NameGuidReference(((IObject)_alarmClass).MetaObject.ObjectGuid, ((IObject)_alarmClass).MetaObject.Name);
		}
	}

	public IMessage Replace(AlarmProperty prop, long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Expected I4, but got Unknown
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		IMessage result = null;
		switch (prop - 1)
		{
		case 0:
			result = (IMessage)(object)new AlarmManagementMessage(Strings.NoReplaceAlarmID_Error, moAlarmGroup.ProjectHandle, moAlarmGroup.ObjectGuid, nPosition, (Severity)2);
			break;
		case 3:
			AlarmCommon.Replace(ref _stDeactivation, nPositionOffset, nLength, stReplacement);
			break;
		case 6:
			AlarmCommon.Replace(ref _stMinPendingTime, nPositionOffset, nLength, stReplacement);
			break;
		case 7:
			AlarmCommon.Replace(ref _stLatchVariable1, nPositionOffset, nLength, stReplacement);
			break;
		case 8:
			AlarmCommon.Replace(ref _stLatchVariable2, nPositionOffset, nLength, stReplacement);
			break;
		case 2:
			if (_observationType != null)
			{
				result = _observationType.Replace(nPosition, position, nPositionOffset, nLength, stReplacement, moAlarmGroup);
			}
			break;
		}
		return result;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		return false;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol)
	{
		bool result = false;
		int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)4);
		int columnIndex2 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)8);
		int columnIndex3 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)9);
		if (byCol == columnIndex)
		{
			_stDeactivation = AlarmCommon.Replace(_stDeactivation, renameOperation, node);
			result = true;
		}
		else if (byCol == columnIndex2)
		{
			_stLatchVariable1 = AlarmCommon.Replace(_stLatchVariable1, renameOperation, node);
			result = true;
		}
		else if (byCol == columnIndex3)
		{
			_stLatchVariable2 = AlarmCommon.Replace(_stLatchVariable2, renameOperation, node);
			result = true;
		}
		return result;
	}

	public void AddLatchVariable()
	{
		if (_latchVariables == null)
		{
			_latchVariables = new ArrayList();
		}
		_latchVariables.Add(string.Empty);
	}

	public void RemoveLatchVariable(int iWhichLatchVariable)
	{
		int effectiveLatchVarIndex = GetEffectiveLatchVarIndex(iWhichLatchVariable);
		_latchVariables.RemoveAt(effectiveLatchVarIndex);
	}

	public string GetLatchVariable(int iWhichLatchVariable)
	{
		string text = null;
		switch (iWhichLatchVariable)
		{
		case 1:
			return _stLatchVariable1;
		case 2:
			return _stLatchVariable2;
		default:
		{
			int effectiveLatchVarIndex = GetEffectiveLatchVarIndex(iWhichLatchVariable);
			return _latchVariables[effectiveLatchVarIndex] as string;
		}
		}
	}

	public void SetLatchVariable(int iWhichLatchVariable, string stVariable)
	{
		switch (iWhichLatchVariable)
		{
		case 1:
			_stLatchVariable1 = stVariable;
			break;
		case 2:
			_stLatchVariable2 = stVariable;
			break;
		default:
		{
			int effectiveLatchVarIndex = GetEffectiveLatchVarIndex(iWhichLatchVariable);
			_latchVariables[effectiveLatchVarIndex] = stVariable;
			break;
		}
		}
	}

	public void AddMessage()
	{
		if (_messages == null)
		{
			_messages = new ArrayList();
		}
		_messages.Add(string.Empty);
	}

	public void RemoveMessage(int iWhichMessage)
	{
		int effectiveMessageIndex = GetEffectiveMessageIndex(iWhichMessage);
		_messages.RemoveAt(effectiveMessageIndex);
	}

	public string GetMessageID(int iWhichMessage)
	{
		int effectiveMessageIndex = GetEffectiveMessageIndex(iWhichMessage);
		return _messages[effectiveMessageIndex] as string;
	}

	public void SetMessageID(int iWhichMessage, string stID)
	{
		int effectiveMessageIndex = GetEffectiveMessageIndex(iWhichMessage);
		_messages[effectiveMessageIndex] = stID;
	}

	public bool Remove(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node, out bool bDeleteObject)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		bDeleteObject = false;
		int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)4);
		int columnIndex2 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)8);
		int columnIndex3 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)9);
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int num = 0;
		byte b = 0;
		long position = ((IMessage)node).Position;
		EditorPosition val2 = (EditorPosition)position;
		((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val2, ref val, ref num, ref b);
		if (b == columnIndex)
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stDeactivation);
		}
		else if (b == columnIndex2)
		{
			_stLatchVariable1 = string.Empty;
			result = true;
		}
		else if (b == columnIndex3)
		{
			_stLatchVariable2 = string.Empty;
			result = true;
		}
		return result;
	}

	public bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)4);
		int columnIndex2 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)8);
		int columnIndex3 = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)9);
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int num = 0;
		byte b = 0;
		long position = ((IMessage)node).Position;
		EditorPosition val2 = (EditorPosition)position;
		((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val2, ref val, ref num, ref b);
		if (b == columnIndex)
		{
			if (!string.IsNullOrEmpty(_stDeactivation))
			{
				result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stDeactivation);
			}
		}
		else if (b == columnIndex2)
		{
			if (!string.IsNullOrEmpty(_stLatchVariable1))
			{
				result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stLatchVariable1);
			}
		}
		else if (b == columnIndex3 && !string.IsNullOrEmpty(_stLatchVariable2))
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stLatchVariable2);
		}
		return result;
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = (list = new List<string>());
		if (!string.IsNullOrEmpty(_stDeactivation))
		{
			list.Add(_stDeactivation);
		}
		if (!string.IsNullOrEmpty(_stLatchVariable1))
		{
			list.Add(_stLatchVariable1);
		}
		if (!string.IsNullOrEmpty(_stLatchVariable2))
		{
			list.Add(_stLatchVariable2);
		}
		if (_latchVariables != null)
		{
			int count = _latchVariables.Count;
			for (int i = 0; i < count; i++)
			{
				string text = _latchVariables[i] as string;
				if (!string.IsNullOrEmpty(text))
				{
					list.Add(text);
				}
			}
		}
		if (_observationType is IHasExpression hasExpression)
		{
			list.AddRange(hasExpression.DetermineExpressions());
		}
		return list;
	}

	public override bool Equals(object obj)
	{
		if (obj is Alarm)
		{
			Alarm alarm = (Alarm)obj;
			return _stID.Equals(alarm._stID);
		}
		return false;
	}

	public override int GetHashCode()
	{
		if (_stID == null)
		{
			return 0;
		}
		return _stID.GetHashCode();
	}

	internal void ReleaseAlarmClassReference(int nProjectHandle)
	{
		if (_alarmClassReference != null)
		{
			string name = _alarmClassReference.Name;
			try
			{
				name = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, _alarmClassReference.Guid).Name;
			}
			catch (Exception)
			{
			}
			NameGuidReference alarmClassReference = new NameGuidReference(Guid.Empty, name);
			_alarmClassReference = alarmClassReference;
			_alarmClass = null;
		}
	}
}
