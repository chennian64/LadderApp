using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AbstractAlarmClassObject : AlarmConfigurationChildObject, IAlarmClassObject2, IAlarmClassObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable, IFindReplace3, IFindReplace2, IFindReplace, IUpdateableGuids
{
	[DefaultSerialization("InternalID")]
	[StorageVersion("3.4.4.0")]
	[StorageDefaultValue(0u)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected uint _uiID;

	[DefaultSerialization("Priority")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue((byte)0)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected byte _byPriority;

	[DefaultSerialization("Archiving")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bArchiving;

	[DefaultSerialization("AcknowledgeMethod")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(/*Could not decode attribute arguments.*/)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected AcknowledgeMethod _acknowledgeMethod = (AcknowledgeMethod)1;

	[DefaultSerialization("AcknowledgeSeparately")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bAcknowledgeSeparately;

	[DefaultSerialization("NotificationActions")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected ArrayList _notificationActions = new ArrayList();

	[DefaultSerialization("DisplayOptions")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Hashtable _htDisplayOptions = new Hashtable();

	public abstract Guid Namespace { get; }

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

	public byte Priority
	{
		get
		{
			return _byPriority;
		}
		set
		{
			_byPriority = value;
		}
	}

	public AcknowledgeMethod AcknowledgeMethod
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _acknowledgeMethod;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_acknowledgeMethod = value;
		}
	}

	public bool AcknowledgeSeparately
	{
		get
		{
			return _bAcknowledgeSeparately;
		}
		set
		{
			_bAcknowledgeSeparately = value;
		}
	}

	public bool Archiving
	{
		get
		{
			return _bArchiving;
		}
		set
		{
			_bArchiving = value;
		}
	}

	public IAlarmNotificationAction[] NotificationActions
	{
		get
		{
			//IL_0023: Unknown result type (might be due to invalid IL or missing references)
			//IL_0029: Expected O, but got Unknown
			IAlarmNotificationAction[] array = (IAlarmNotificationAction[])(object)new IAlarmNotificationAction[_notificationActions.Count];
			for (int i = 0; i < _notificationActions.Count; i++)
			{
				array[i] = (IAlarmNotificationAction)_notificationActions[i];
			}
			return array;
		}
	}

	public AbstractAlarmClassObject()
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Expected O, but got Unknown
		APEnvironment.LanguageModelMgr.SignatureChanged += new SignatureChangedEventHandler(OnSignatureChanged);
	}

	~AbstractAlarmClassObject()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		try
		{
			APEnvironment.LanguageModelMgr.SignatureChanged -= new SignatureChangedEventHandler(OnSignatureChanged);
		}
		finally
		{
			((object)this).Finalize();
		}
	}

	private void OnSignatureChanged(object sender, SignatureChangedEventArgs e)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Invalid comparison between I4 and Unknown
		//IL_00af: Unknown result type (might be due to invalid IL or missing references)
		if (103 != (int)e.OldSignature.POUType)
		{
			return;
		}
		bool flag = false;
		IAlarmNotificationAction[] notificationActions = NotificationActions;
		for (int i = 0; i < notificationActions.Length; i++)
		{
			if (flag)
			{
				break;
			}
			if (notificationActions[i].Executable is CallNotifiable callNotifiable)
			{
				flag = callNotifiable.UsesAdditionalParameterStructure(e.OldSignature);
			}
		}
		if (!flag || _metaObject == null)
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((_metaObject == null || !_metaObject.IsToModify) ? ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_metaObject.ProjectHandle, _metaObject.ObjectGuid) : _metaObject);
		}
		catch (Exception)
		{
		}
		if (val == null)
		{
			return;
		}
		notificationActions = ((IAlarmClassObject)val.Object).NotificationActions;
		for (int i = 0; i < notificationActions.Length; i++)
		{
			if (notificationActions[i].Executable is CallNotifiable callNotifiable2 && callNotifiable2.UsesAdditionalParameterStructure(e.OldSignature))
			{
				callNotifiable2.UpdateAdditionalParameterStructure(e.OldSignature, e.NewSignature);
			}
		}
		((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
	}

	public void AddNotificationAction(IAlarmNotificationAction alarmNotificationAction)
	{
		_notificationActions.Add(alarmNotificationAction);
	}

	public void RemoveNotificationAction(IAlarmNotificationAction alarmNotificationAction)
	{
		_notificationActions.Remove(alarmNotificationAction);
	}

	public void RemoveNotificationActionAt(int iIndex)
	{
		if (0 <= iIndex && iIndex < _notificationActions.Count)
		{
			_notificationActions.RemoveAt(iIndex);
		}
	}

	public void InsertNotificationActionAt(IAlarmNotificationAction alarmNotificationAction, int iIndex)
	{
		if (0 <= iIndex && iIndex < _notificationActions.Count)
		{
			_notificationActions.Insert(iIndex, alarmNotificationAction);
		}
		else if (iIndex == _notificationActions.Count)
		{
			_notificationActions.Add(alarmNotificationAction);
		}
	}

	public IDisplayOptions GetDisplayOptions(AlarmState alarmState)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		IDisplayOptions result = null;
		if (_htDisplayOptions.ContainsKey(alarmState))
		{
			result = (IDisplayOptions)_htDisplayOptions[alarmState];
		}
		return result;
	}

	public void SetDisplayOptions(AlarmState alarmState, IDisplayOptions displayOptions)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		RemoveDisplayOptions(alarmState);
		_htDisplayOptions.Add(alarmState, displayOptions);
	}

	public void RemoveDisplayOptions(AlarmState alarmState)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		if (_htDisplayOptions.ContainsKey(alarmState))
		{
			_htDisplayOptions.Remove(alarmState);
		}
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(long nPosition, int nLength)
	{
		return GetSearchableTextBlocks();
	}

	public SearchableTextBlock[] GetSearchableTextBlocks()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Expected O, but got Unknown
		//IL_0074: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0113: Unknown result type (might be due to invalid IL or missing references)
		//IL_0118: Unknown result type (might be due to invalid IL or missing references)
		//IL_0127: Unknown result type (might be due to invalid IL or missing references)
		//IL_012e: Expected O, but got Unknown
		//IL_014d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0156: Expected I4, but got Unknown
		//IL_0151: Unknown result type (might be due to invalid IL or missing references)
		//IL_0156: Unknown result type (might be due to invalid IL or missing references)
		//IL_015f: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		AlarmConfigurationChildObject.AddSearchableTextBlock(list, _byPriority.ToString(), (EditorPosition)1);
		int num = 0;
		EditorPosition val = (EditorPosition)0;
		int count = _notificationActions.Count;
		for (int i = 0; i < count; i++)
		{
			IAlarmNotificationAction val2 = (IAlarmNotificationAction)_notificationActions[i];
			APEnvironment.AlarmNotificationTableColumns.Initialize(val2.StateGraph.Transitions.Length);
			num = APEnvironment.AlarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)2);
			val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, i, (byte)num);
			if (val2.Executable != null)
			{
				SearchableTextBlock[] searchableTextBlocks = val2.Executable.GetSearchableTextBlocks(val, i);
				if (searchableTextBlocks != null && searchableTextBlocks.Length != 0)
				{
					list.AddRange(searchableTextBlocks);
				}
			}
			if (!string.IsNullOrEmpty(val2.Deactivation))
			{
				num = APEnvironment.AlarmNotificationTableColumns.GetColumnIndex((AlarmNotificationActionProperty)3);
				val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, i, (byte)num);
				AlarmConfigurationChildObject.AddSearchableTextBlock(list, val2.Deactivation, val);
			}
		}
		foreach (object key in _htDisplayOptions.Keys)
		{
			if (key is AlarmState val3)
			{
				IDisplayOptions val4 = (IDisplayOptions)_htDisplayOptions[key];
				if (val4 != null && val4.BitmapID != null)
				{
					num = APEnvironment.DisplayOptionsTableColumns.GetColumnIndex((DisplayOptionsProperty)4);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)2, (int)val3, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, val4.BitmapID, val);
				}
			}
		}
		return list.ToArray();
	}

	public void Replace(long nPosition, int nLength, string stReplacement)
	{
		Replace2(nPosition, nLength, stReplacement);
	}

	public virtual void UpdateGuids()
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		IAlarmNotificationAction[] notificationActions = NotificationActions;
		if (notificationActions == null)
		{
			return;
		}
		for (int i = 0; i < notificationActions.Length; i++)
		{
			if (notificationActions[i] is IUpdateableGuids)
			{
				((IUpdateableGuids)notificationActions[i]).UpdateGuids();
			}
		}
	}

	protected override string GetContentString(EditorPosition position)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between I8 and Unknown
		if (1 == (long)position)
		{
			return _byPriority.ToString();
		}
		return string.Empty;
	}

	protected override string GetContentString(EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Expected I4, but got Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Invalid comparison between Unknown and I4
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Invalid comparison between Unknown and I4
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Invalid comparison between Unknown and I4
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
		string result = string.Empty;
		IAlarmNotificationAction alarmNotificationAction = null;
		AlarmNotificationActionProperty val = (AlarmNotificationActionProperty)0;
		switch (subElement - 1)
		{
		case 0:
			val = DetermineAlarmNotificationAction(iRowIdentifier, byCol, out alarmNotificationAction);
			if ((int)val != 2)
			{
				if ((int)val == 3)
				{
					result = alarmNotificationAction.Deactivation;
				}
			}
			else
			{
				result = alarmNotificationAction.Executable.GetContentString(position);
			}
			break;
		case 1:
		{
			IDisplayOptions displayOptions = null;
			DisplayOptionsProperty val3 = DetermineDisplayOptions(iRowIdentifier, byCol, out displayOptions);
			if ((int)val3 == 4 && displayOptions.BitmapID != null)
			{
				result = displayOptions.BitmapID;
			}
			break;
		}
		case 3:
		{
			int iRowIdentifier2 = (int)position;
			val = DetermineAlarmNotificationAction(iRowIdentifier2, 0, out alarmNotificationAction);
			if (alarmNotificationAction != null && alarmNotificationAction.Executable != null)
			{
				EditorPosition val2 = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)4, iRowIdentifier, byCol);
				result = alarmNotificationAction.Executable.GetContentString(val2);
			}
			break;
		}
		}
		return result;
	}

	protected override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between I8 and Unknown
		if (1 == (long)position)
		{
			string stString = _byPriority.ToString();
			AlarmCommon.Replace(ref stString, nPositionOffset, nLength, stReplacement);
			byte result = 0;
			if (!byte.TryParse(stString, out result))
			{
				return (IMessage)(object)new AlarmManagementMessage(Strings.NoReplacePriority_Error, _metaObject.ProjectHandle, _metaObject.ObjectGuid, nPosition, (Severity)2);
			}
			_byPriority = result;
		}
		return null;
	}

	protected override IMessage Replace(long nPosition, EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Expected I4, but got Unknown
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0051: Invalid comparison between I4 and Unknown
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		//IL_009d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		IMessage result = null;
		switch (subElement - 1)
		{
		case 0:
		{
			IAlarmNotificationAction alarmNotificationAction = null;
			AlarmNotificationActionProperty val = DetermineAlarmNotificationAction(iRowIdentifier, byCol, out alarmNotificationAction);
			result = alarmNotificationAction.Replace(val, position, nPositionOffset, nLength, stReplacement);
			break;
		}
		case 1:
		{
			IDisplayOptions displayOptions = null;
			DisplayOptionsProperty val3 = DetermineDisplayOptions(iRowIdentifier, byCol, out displayOptions);
			if (4 == (int)val3)
			{
				result = (IMessage)(object)new AlarmManagementMessage(Strings.NoReplaceBitmapId_Error, _metaObject.ProjectHandle, _metaObject.ObjectGuid, nPosition, (Severity)4);
			}
			break;
		}
		case 3:
		{
			int iRowIdentifier2 = (int)position;
			IAlarmNotificationAction alarmNotificationAction;
			AlarmNotificationActionProperty val = DetermineAlarmNotificationAction(iRowIdentifier2, 0, out alarmNotificationAction);
			if (alarmNotificationAction != null && alarmNotificationAction.Executable != null)
			{
				EditorPosition val2 = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)4, iRowIdentifier, byCol);
				result = alarmNotificationAction.Replace((AlarmNotificationActionProperty)2, val2, nPositionOffset, nLength, stReplacement);
			}
			break;
		}
		}
		return result;
	}

	private AlarmNotificationActionProperty DetermineAlarmNotificationAction(int iRowIdentifier, byte byCol, out IAlarmNotificationAction alarmNotificationAction)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Expected O, but got Unknown
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		alarmNotificationAction = null;
		if (0 > iRowIdentifier || iRowIdentifier >= _notificationActions.Count)
		{
			return (AlarmNotificationActionProperty)0;
		}
		alarmNotificationAction = (IAlarmNotificationAction)_notificationActions[iRowIdentifier];
		APEnvironment.AlarmNotificationTableColumns.Initialize(alarmNotificationAction.StateGraph.Transitions.Length);
		return APEnvironment.AlarmNotificationTableColumns.GetProperty((int)byCol);
	}

	private DisplayOptionsProperty DetermineDisplayOptions(int iRowIdentifier, byte byCol, out IDisplayOptions displayOptions)
	{
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		displayOptions = null;
		DisplayOptionsProperty result = (DisplayOptionsProperty)0;
		AlarmState val = (AlarmState)iRowIdentifier;
		if (_htDisplayOptions.ContainsKey(val))
		{
			displayOptions = (IDisplayOptions)_htDisplayOptions[val];
			result = APEnvironment.DisplayOptionsTableColumns.GetProperty((int)byCol);
		}
		return result;
	}

	protected void Copy(AbstractAlarmClassObject source, AbstractAlarmClassObject target)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		AbstractAlarmClassObject abstractAlarmClassObject = (AlarmClassTemplateObject)((GenericObject)source).Clone();
		target._byPriority = abstractAlarmClassObject._byPriority;
		target._bArchiving = abstractAlarmClassObject._bArchiving;
		target._acknowledgeMethod = abstractAlarmClassObject._acknowledgeMethod;
		target._bAcknowledgeSeparately = abstractAlarmClassObject._bAcknowledgeSeparately;
		target._notificationActions = abstractAlarmClassObject._notificationActions;
		target._htDisplayOptions = abstractAlarmClassObject._htDisplayOptions;
	}
}
