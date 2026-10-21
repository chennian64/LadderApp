#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{21F4ED1D-EC95-4666-820E-4ABF64D93D6B}")]
[StorageVersion("3.4.3.0")]
internal sealed class AlarmGroupObject : AlarmConfigurationChildObject, IAlarmGroupObject3, IAlarmGroupObject2, IAlarmGroupObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelProvider3, ILanguageModelProvider2, ILanguageModelProvider, ITextualDataSourceLanguageModelProvider, IFindReplace3, IFindReplace2, IFindReplace, IUpdateableGuids, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, IHasExpression
{
	private class AlarmComparer : IComparer<IAlarm>
	{
		public int Compare(IAlarm x, IAlarm y)
		{
			return x.InternalID.CompareTo(y.InternalID);
		}
	}

	private class AlarmIdGenerator : DefaultUniqueIdGenerator, IUniqueIdGenerator
	{
		void IUniqueIdGenerator.Reset()
		{
			Reset();
		}

		long IUniqueIdGenerator.GetNext(bool bMarkAsUsed)
		{
			return GetNext(bMarkAsUsed);
		}

		void IUniqueIdGenerator.Use(long nId)
		{
			Use(nId);
		}

		bool IUniqueIdGenerator.IsUsed(long nId)
		{
			return IsUsed(nId);
		}

		void IUniqueIdGenerator.RestoreFromString(string st)
		{
			RestoreFromString(st);
		}

		string IUniqueIdGenerator.StoreToString()
		{
			return StoreToString();
		}
	}

	[DefaultSerialization("InternalID")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(0u)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private uint _uiID;

	[DefaultSerialization("Deactivation")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stDeactivation;

	[DefaultSerialization("Alarms")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Hashtable _htAlarms = new Hashtable();

	[DefaultSerialization("TextListReference")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private NameGuidReference _textListReference;

	[DefaultSerialization("AlarmStorage")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private NameGuidReference _alarmStorageReference;

	[DefaultSerialization("LanguageModelData")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private AlarmGroupLanguageModelData _alarmGroupLanguageModelData = new AlarmGroupLanguageModelData();

	private ITextListObject _textList;

	private IAlarmStorageObject _alarmStorage;

	private Dictionary<uint, IAlarm> _htAlarmsByInternalID;

	private Dictionary<IAlarm, long> _htEnumValuesByAlarms;

	private AlarmIdGenerator _idGen = new AlarmIdGenerator();

	public Guid Namespace => Guids.ALARM_GROUP_NAMESPACE;

	internal NameGuidReference TextListReference
	{
		get
		{
			return _textListReference;
		}
		set
		{
			_textListReference = value;
		}
	}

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

	public IAlarm[] Alarms
	{
		get
		{
			//IL_0030: Unknown result type (might be due to invalid IL or missing references)
			//IL_0036: Expected O, but got Unknown
			IAlarm[] array = (IAlarm[])(object)new IAlarm[_htAlarms.Count];
			int num = 0;
			foreach (object value in _htAlarms.Values)
			{
				array[num] = (IAlarm)value;
				num++;
			}
			List<IAlarm> list = new List<IAlarm>();
			list.AddRange(array);
			list.Sort(new AlarmComparer());
			return list.ToArray();
		}
	}

	public ITextListObject TextList
	{
		get
		{
			//IL_0097: Unknown result type (might be due to invalid IL or missing references)
			//IL_00a1: Expected O, but got Unknown
			//IL_008a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0056: Unknown result type (might be due to invalid IL or missing references)
			//IL_0060: Expected O, but got Unknown
			if (_textList != null && ((IObject)_textList).MetaObject == null)
			{
				_textList = null;
			}
			if (_textList == null && _textListReference != null)
			{
				int projectHandle = _metaObject.ProjectHandle;
				try
				{
					IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(projectHandle, _textListReference.Guid);
					_textList = (ITextListObject)objectToRead.Object;
				}
				catch (InvalidObjectGuidException)
				{
					string name = _textListReference.Name;
					IMetaObject val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindObject(projectHandle, typeof(ITextListObject), name);
					if (val == null)
					{
						throw new TextListNotFoundException(name);
					}
					_textList = (ITextListObject)val.Object;
				}
			}
			return _textList;
		}
		set
		{
			_textList = value;
		}
	}

	public bool NeedsContextForLanguageModelProvision => false;

	internal AlarmGroupLanguageModelData LanguageModelData => _alarmGroupLanguageModelData;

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

	[DefaultSerialization("UniqueIdGenerator")]
	[StorageVersion("3.4.4.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string AlarmIdGeneratorString
	{
		get
		{
			return _idGen.StoreToString();
		}
		set
		{
			_idGen.RestoreFromString(value);
		}
	}

	public AlarmGroupObject()
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Expected O, but got Unknown
		APEnvironment.TextListObjectChangeNotifier.TextListRowChanged += new TextListRowEventHandler(OnTextListRowChanged);
		_uiID = 0u;
	}

	~AlarmGroupObject()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		try
		{
			APEnvironment.TextListObjectChangeNotifier.TextListRowChanged -= new TextListRowEventHandler(OnTextListRowChanged);
		}
		finally
		{
			((object)this).Finalize();
		}
	}

	internal bool IsAlarmStorageConfigured()
	{
		if (_alarmStorageReference == null)
		{
			return _alarmStorage != null;
		}
		return true;
	}

	private void OnTextListRowChanged(object sender, TextListRowChangedEventArgs e)
	{
		if (e.ColumnIndex != 0 || _textListReference == null || !(Guid.Empty != e.ObjectGuid))
		{
			return;
		}
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(e.ProjectHandle, e.ObjectGuid);
		if (e.ObjectGuid.Equals(_textListReference.Guid) || objectToRead.Name.Equals(_textListReference.Name))
		{
			Guid gdObject = Guid.Empty;
			int iProjectHandle = -1;
			if (_metaObject != null)
			{
				gdObject = _metaObject.ObjectGuid;
				iProjectHandle = _metaObject.ProjectHandle;
			}
			UpdateAlarmID(e);
			UpdateHigherPrioAlarmReferences(e, gdObject, iProjectHandle);
		}
	}

	internal void SetChanged()
	{
		IMetaObject changeableObject = GetChangeableObject();
		if (changeableObject != null)
		{
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(changeableObject, true, (object)null);
		}
	}

	private IMetaObject GetChangeableObject()
	{
		IMetaObject result = null;
		if (_metaObject != null)
		{
			if (_metaObject != null && _metaObject.IsToModify)
			{
				result = _metaObject;
			}
			else
			{
				try
				{
					result = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_metaObject.ProjectHandle, _metaObject.ObjectGuid);
				}
				catch
				{
				}
			}
		}
		return result;
	}

	private void UpdateAlarmID(TextListRowChangedEventArgs e)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Expected O, but got Unknown
		IAlarm alarm = GetAlarm(e.OldValue);
		if (alarm == null)
		{
			return;
		}
		IMetaObject changeableObject = GetChangeableObject();
		if (changeableObject != null)
		{
			IAlarmGroupObject val = (IAlarmGroupObject)changeableObject.Object;
			alarm = val.GetAlarm(e.OldValue);
			if (alarm == null)
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(changeableObject, false, (object)null);
				return;
			}
			val.RemoveAlarm(alarm);
			alarm.ID = e.NewValue;
			val.AddAlarm(alarm);
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(changeableObject, true, (object)null);
		}
	}

	private void UpdateHigherPrioAlarmReferences(TextListRowChangedEventArgs e, Guid gdObject, int iProjectHandle)
	{
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ac: Expected O, but got Unknown
		IAlarm[] alarms = Alarms;
		if (alarms == null)
		{
			return;
		}
		Dictionary<string, object> dictionary = new Dictionary<string, object>();
		for (int i = 0; i < alarms.Length; i++)
		{
			if (!string.IsNullOrEmpty(alarms[i].HigherPrioAlarm) && alarms[i].HigherPrioAlarm != null && e.OldValue.Equals(alarms[i].HigherPrioAlarm))
			{
				dictionary.Add(alarms[i].ID, null);
			}
		}
		if (0 >= dictionary.Count)
		{
			return;
		}
		if (_metaObject == null && gdObject != Guid.Empty && iProjectHandle != -1)
		{
			_metaObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(iProjectHandle, gdObject);
		}
		IMetaObject changeableObject = GetChangeableObject();
		if (changeableObject == null)
		{
			return;
		}
		IAlarmGroupObject val = (IAlarmGroupObject)changeableObject.Object;
		foreach (string key in dictionary.Keys)
		{
			val.GetAlarm(key).HigherPrioAlarm = e.NewValue;
		}
		((IObjectManager)APEnvironment.ObjectMgr).SetObject(changeableObject, true, (object)null);
	}

	private IAlarm FindAlarmByInternalID(uint id)
	{
		return Fun.Find((IAlarm alarm) => alarm.InternalID == id, _htAlarms.Values.Cast<IAlarm>());
	}

	public void AddAlarm(IAlarm alarm)
	{
		if (_htAlarms.ContainsKey(alarm.ID))
		{
			return;
		}
		if (alarm.InternalID == 0 || FindAlarmByInternalID(alarm.InternalID) != null)
		{
			Alarm alarm2 = alarm as Alarm;
			Debug.Assert(alarm2 != null, "Class AlarmGroupObject needs an instance of Alarm in method AddAlarm");
			alarm2.InternalID = (uint)_idGen.GetNext(bMarkAsUsed: true);
			while (FindAlarmByInternalID(alarm2.InternalID) != null)
			{
				alarm2.InternalID = (uint)_idGen.GetNext(bMarkAsUsed: true);
			}
		}
		_idGen.Use(alarm.InternalID);
		_htAlarms.Add(alarm.ID, alarm);
		if (_htAlarmsByInternalID != null)
		{
			Debug.Assert(!_htAlarmsByInternalID.ContainsKey(alarm.InternalID), "!_htAlarmsByInternalID.ContainsKey(alarm.InternalID)");
			_htAlarmsByInternalID.Add(alarm.InternalID, alarm);
		}
		FillEnumValuesHashtable();
	}

	public void RemoveAlarm(IAlarm alarm)
	{
		if (_htAlarms.ContainsKey(alarm.ID))
		{
			_htAlarms.Remove(alarm.ID);
			if (_htAlarmsByInternalID != null)
			{
				_htAlarmsByInternalID.Remove(alarm.InternalID);
			}
			FillEnumValuesHashtable();
		}
		else
		{
			Debug.Assert(condition: false, $"Alarm with ID '{alarm.ID}' not found in hashtable");
		}
	}

	public IAlarm GetAlarm(string stID)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Expected O, but got Unknown
		IAlarm result = null;
		if (_htAlarms.ContainsKey(stID))
		{
			result = (IAlarm)_htAlarms[stID];
		}
		return result;
	}

	public IAlarm GetAlarm(uint uiID)
	{
		if (_htAlarmsByInternalID == null)
		{
			_htAlarmsByInternalID = new Dictionary<uint, IAlarm>();
			IAlarm[] alarms = Alarms;
			if (alarms != null)
			{
				for (int i = 0; i < alarms.Length; i++)
				{
					_htAlarmsByInternalID[alarms[i].InternalID] = alarms[i];
				}
			}
		}
		IAlarm value = null;
		_htAlarmsByInternalID.TryGetValue(uiID, out value);
		return value;
	}

	public IAlarmStorageObject GetAlarmStorage(int iProjectHandle)
	{
		//IL_0085: Unknown result type (might be due to invalid IL or missing references)
		//IL_008f: Expected O, but got Unknown
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Expected O, but got Unknown
		if ((_alarmStorage == null && _alarmStorageReference != null) || (_alarmStorage != null && ((IObject)_alarmStorage).MetaObject == null))
		{
			try
			{
				IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(iProjectHandle, _alarmStorageReference.Guid);
				_alarmStorage = (IAlarmStorageObject)objectToRead.Object;
			}
			catch (InvalidObjectGuidException)
			{
				string name = _alarmStorageReference.Name;
				IMetaObject val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindObject(iProjectHandle, typeof(IAlarmStorageObject), name);
				if (val == null)
				{
					throw new AlarmStorageNotFoundException(name);
				}
				_alarmStorage = (IAlarmStorageObject)val.Object;
			}
		}
		return _alarmStorage;
	}

	public void SetAlarmStorage(IAlarmStorageObject value)
	{
		_alarmStorage = value;
		if (value == null)
		{
			_alarmStorageReference = null;
		}
		else
		{
			_alarmStorageReference = new NameGuidReference(((IObject)_alarmStorage).MetaObject.ObjectGuid, ((IObject)_alarmStorage).MetaObject.Name);
		}
	}

	public void SetTextList(ITextListObject textListObject)
	{
		NameGuidReference textListReference = new NameGuidReference(((IObject)textListObject).MetaObject.ObjectGuid, ((IObject)textListObject).MetaObject.Name);
		_textList = textListObject;
		TextListReference = textListReference;
	}

	public string GetLanguageModel2(out List<List<string>> codeTables)
	{
		codeTables = new List<List<string>>();
		return DoGetLanguageModel(codeTables, null, null, null);
	}

	public string GetLanguageModel()
	{
		return DoGetLanguageModel(null, null, null, null);
	}

	public string GetLanguageModel(string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		return DoGetLanguageModel(null, stPrefix, stAppPath, dutMembers);
	}

	private string DoGetLanguageModel(List<List<string>> codeTables, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		EventListener.CheckVisuRelevantAlarmObjectChanged(((object)this).GetType(), _metaObject.ProjectHandle, _metaObject.ObjectGuid, _metaObject.ObjectGuid);
		return new AlarmGroupSTCodeGenerator(this, stPrefix, stAppPath, dutMembers).GetLanguageModel(codeTables);
	}

	private Dictionary<uint, List<IAlarm>> FillDictInternalId2AlarmsUsingThatId()
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Expected O, but got Unknown
		Dictionary<uint, List<IAlarm>> dictionary = new Dictionary<uint, List<IAlarm>>();
		foreach (IAlarm value2 in _htAlarms.Values)
		{
			IAlarm val = value2;
			if (!dictionary.TryGetValue(val.InternalID, out var value))
			{
				value = new List<IAlarm>();
				dictionary.Add(val.InternalID, value);
			}
			value.Add(val);
		}
		return dictionary;
	}

	internal bool ContainsAmbigousAlarmIDs()
	{
		foreach (KeyValuePair<uint, List<IAlarm>> item in FillDictInternalId2AlarmsUsingThatId())
		{
			if (item.Value.Count > 1)
			{
				return true;
			}
		}
		return false;
	}

	internal bool ContainsAlarmID0()
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Expected O, but got Unknown
		bool flag = false;
		foreach (IAlarm value in _htAlarms.Values)
		{
			IAlarm val = value;
			flag = val.InternalID == 0;
			if (flag)
			{
				break;
			}
		}
		return flag;
	}

	internal bool DistributeInternalAlarmIDs()
	{
		Dictionary<uint, List<IAlarm>> dictionary = FillDictInternalId2AlarmsUsingThatId();
		uint num = Fun.Foldl1(dictionary.Keys, Math.Max);
		bool result = false;
		foreach (KeyValuePair<uint, List<IAlarm>> item in dictionary)
		{
			if (item.Value.Count > 1)
			{
				result = true;
				for (int i = 1; i < item.Value.Count; i++)
				{
					Alarm obj = item.Value[i] as Alarm;
					Debug.Assert(obj != null, "Class AlarmGroupObject needs an instance of Alarm in method DistributeInternalAlarmIDs");
					num = (obj.InternalID = num + 1);
				}
				_htAlarmsByInternalID = null;
			}
		}
		_idGen.Use(num);
		return result;
	}

	internal bool EliminateInternalAlarmIDs0()
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Expected O, but got Unknown
		bool result = false;
		foreach (IAlarm value in _htAlarms.Values)
		{
			IAlarm val = value;
			if (val.InternalID == 0 && val is Alarm alarm)
			{
				result = true;
				alarm.InternalID = (uint)_idGen.GetNext(bMarkAsUsed: true);
			}
		}
		return result;
	}

	internal void ReleaseAlarmClassReferences(int nProjectHandle)
	{
		IAlarm[] alarms = Alarms;
		if (alarms == null)
		{
			return;
		}
		for (int i = 0; i < alarms.Length; i++)
		{
			if (alarms[i] is Alarm alarm)
			{
				alarm.ReleaseAlarmClassReference(nProjectHandle);
			}
		}
	}

	protected override string RowIdentifierToString(int iRowIdentifier, EmbeddedSubelement subElement)
	{
		foreach (string key in _htAlarms.Keys)
		{
			if (iRowIdentifier == key.GetHashCode())
			{
				return string.Format(Strings.PositionTextID_Text, key);
			}
		}
		return string.Format(Strings.PositionTextID_Text, iRowIdentifier);
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(long nPosition, int nLength)
	{
		return GetSearchableTextBlocks();
	}

	public SearchableTextBlock[] GetSearchableTextBlocks()
	{
		//IL_0050: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_007d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		//IL_012f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0134: Unknown result type (might be due to invalid IL or missing references)
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_016d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0172: Unknown result type (might be due to invalid IL or missing references)
		//IL_017d: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_01aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b4: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stDeactivation))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stDeactivation, (EditorPosition)101);
		}
		IAlarm[] alarms = Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				int hashCode = alarms[i].ID.GetHashCode();
				int num = 0;
				EditorPosition val = (EditorPosition)0;
				if (!string.IsNullOrEmpty(alarms[i].ID))
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)1);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, alarms[i].ID, val);
				}
				if (!string.IsNullOrEmpty(alarms[i].Deactivation))
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)4);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, alarms[i].Deactivation, val);
				}
				if (!string.IsNullOrEmpty(alarms[i].MinPendingTime))
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)7);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, alarms[i].MinPendingTime, val);
				}
				if (!string.IsNullOrEmpty(alarms[i].LatchVariable1))
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)8);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, alarms[i].LatchVariable1, val);
				}
				if (!string.IsNullOrEmpty(alarms[i].LatchVariable2))
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)9);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					AlarmConfigurationChildObject.AddSearchableTextBlock(list, alarms[i].LatchVariable2, val);
				}
				if (alarms[i].ObservationType != null)
				{
					num = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)3);
					val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)num);
					SearchableTextBlock[] searchableTextBlocks = alarms[i].ObservationType.GetSearchableTextBlocks(val);
					if (searchableTextBlocks != null && searchableTextBlocks.Length != 0)
					{
						list.AddRange(searchableTextBlocks);
					}
				}
			}
		}
		return list.ToArray();
	}

	public void Replace(long nPosition, int nLength, string stReplacement)
	{
		Replace2(nPosition, nLength, stReplacement);
	}

	public void UpdateGuids()
	{
		_alarmGroupLanguageModelData = new AlarmGroupLanguageModelData();
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between I8 and Unknown
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if (101 == (long)val)
		{
			_stDeactivation = AlarmCommon.Replace(_stDeactivation, renameOperation, node);
			result = true;
		}
		return result;
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol)
	{
		return false;
	}

	public bool Remove(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node, out bool bDeleteObject)
	{
		bDeleteObject = false;
		return Refactor(refactoringHelper3, refactoringEvent, crossReferences, objectGuid, node);
	}

	public bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node)
	{
		if (!string.IsNullOrEmpty(_stDeactivation))
		{
			return refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, ((IMessage)node).Position, ref _stDeactivation);
		}
		return false;
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = (list = new List<string>());
		if (!string.IsNullOrEmpty(_stDeactivation))
		{
			list.Add(_stDeactivation);
		}
		IAlarm[] alarms = Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				if (alarms[i] is IHasExpression hasExpression)
				{
					list.AddRange(hasExpression.DetermineExpressions());
				}
			}
		}
		return list;
	}

	protected override string GetContentString(EditorPosition position)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between I8 and Unknown
		if (101 == (long)position)
		{
			return _stDeactivation;
		}
		return string.Empty;
	}

	protected override string GetContentString(EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between I4 and Unknown
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Expected I4, but got Unknown
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		string result = string.Empty;
		if (3 == (int)subElement)
		{
			IAlarm alarm = null;
			AlarmProperty val = DetermineAlarm(iRowIdentifier, byCol, out alarm);
			switch (val - 1)
			{
			case 0:
				result = alarm.ID;
				break;
			case 3:
				result = alarm.Deactivation;
				break;
			case 6:
				result = alarm.MinPendingTime;
				break;
			case 7:
				result = alarm.LatchVariable1;
				break;
			case 8:
				result = alarm.LatchVariable2;
				break;
			case 2:
				if (alarm.ObservationType != null)
				{
					result = alarm.ObservationType.GetContentString(position);
				}
				break;
			}
		}
		return result;
	}

	protected override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between I8 and Unknown
		if (101 == (long)position)
		{
			AlarmCommon.Replace(ref _stDeactivation, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}

	protected override IMessage Replace(long nPosition, EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0002: Invalid comparison between I4 and Unknown
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		if (3 == (int)subElement)
		{
			IAlarm alarm = null;
			AlarmProperty val = DetermineAlarm(iRowIdentifier, byCol, out alarm);
			if (alarm != null)
			{
				return alarm.Replace(val, nPosition, position, nPositionOffset, nLength, stReplacement, _metaObject);
			}
		}
		return null;
	}

	public long GetEnumValue(IAlarm alarm)
	{
		if (_htEnumValuesByAlarms == null)
		{
			_htEnumValuesByAlarms = new Dictionary<IAlarm, long>();
			FillEnumValuesHashtable();
		}
		long value = 0L;
		_htEnumValuesByAlarms.TryGetValue(alarm, out value);
		return value;
	}

	private void FillEnumValuesHashtable()
	{
		if (_htEnumValuesByAlarms == null)
		{
			return;
		}
		_htEnumValuesByAlarms.Clear();
		IAlarm[] alarms = Alarms;
		if (alarms != null)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				_htEnumValuesByAlarms.Add(alarms[i], i);
			}
		}
	}

	private AlarmProperty DetermineAlarm(int iRowIdentifier, byte byCol, out IAlarm alarm)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Expected O, but got Unknown
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0067: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		AlarmProperty result = (AlarmProperty)0;
		alarm = null;
		foreach (string key in _htAlarms.Keys)
		{
			if (iRowIdentifier == key.GetHashCode())
			{
				alarm = (IAlarm)_htAlarms[key];
				break;
			}
		}
		if (alarm != null)
		{
			result = APEnvironment.AlarmTableColumns.GetProperty((int)byCol);
		}
		return result;
	}
}
