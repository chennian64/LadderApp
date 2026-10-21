using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;
using System.Xml;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.LibraryIdentifiers;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmConfigurationSTCodeGenerator : AbstractDataSourceLanguageModelProvider
{
	private class AlarmClassComparer : IComparer<AlarmClassObject>
	{
		public int Compare(AlarmClassObject x, AlarmClassObject y)
		{
			return x.MetaObject.Name.CompareTo(y.MetaObject.Name);
		}
	}

	private static readonly Guid PLUGIN_GUID = PlugInGuidAttribute.FromAssembly(Assembly.GetExecutingAssembly()).Guid;

	internal const string GENERATED_ALARMGROUP_ARRAY_PREFIX = "gen_Arr";

	private const string GENERATED_ALARM_STORAGE_INSTANCE = "gen_Storage";

	private const string METHOD_FB_INIT = "FB_Init";

	private const string METHOD_FB_REINIT = "FB_Reinit";

	private const string METHOD_FB_EXIT = "FB_Exit";

	private const string METHOD_GET_STORAGE = "GetStorage";

	private const string METHOD_HAS_STORAGE = "HasStorage";

	private const string METHOD_REGISTER_VARIABLES = "RegisterVariables";

	private AlarmConfigurationObject _alarmConfigurationObject;

	private AlarmGroupObject[] _alarmGroups;

	private AlarmClassObject[] _usedAlarmClasses;

	private DatabaseFileAlarmStorageObject _storageObject;

	private int _iCountAlarmsWithStorage;

	private int _iMaxCountLatchVariables;

	private AlarmGroupEnumGenerator _alarmGroupEnumGenerator;

	private AlarmGroupInternalEnumGenerator _alarmGroupInternalEnumGenerator;

	private AlarmClassInternalEnumGenerator _alarmClassInternalEnumGenerator;

	private NamespacePrefixedLibraryIdentifiers _libraryIdentifiers;

	internal string AlarmConfigurationFbName => string.Format("{0}{1}_AlarmConfiguration", base.PrefixForDataSource, "__Alm_");

	private string FbDeclaration
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine("{implicit on}");
			for (int i = 0; i < _alarmGroups.Length; i++)
			{
				if (0 < i)
				{
					stringBuilder.AppendLine();
				}
				string alarmGroupFbName = AlarmGroupSTCodeGenerator.GetAlarmGroupFbName(_alarmGroups[i].MetaObject.Name, base.PrefixForDataSource);
				string alarmGroupFbInstanceName = AlarmGroupSTCodeGenerator.GetAlarmGroupFbInstanceName(_alarmGroups[i].MetaObject.Name);
				stringBuilder.AppendFormat("\t{0} : {1};", alarmGroupFbInstanceName, alarmGroupFbName);
				stringBuilder.AppendLine();
				int num = 0;
				if (_alarmGroups[i].Alarms != null)
				{
					num = _alarmGroups[i].Alarms.Length - 1;
				}
				stringBuilder.AppendFormat("\t{0}{1} : ARRAY [0..{2}] OF POINTER TO AlarmManager.Alarm;", "gen_Arr", _alarmGroups[i].MetaObject.Name, num);
			}
			stringBuilder.AppendLine(AttributeDataSourceIgnore);
			string text = stringBuilder.ToString();
			string text2 = string.Empty;
			string text3 = string.Empty;
			AlarmClassObject[] array = DetermineUsedAlarmClasses(_alarmConfigurationObject.MetaObject.ProjectHandle);
			if (array != null)
			{
				string format = "\t{0} : ARRAY [0..{1}] OF POINTER TO {2}AlarmClass;";
				if (CompilerVersions.GE_V35_10)
				{
					format = "\t{0} : ARRAY [0..{1}] OF {2}IAlarmClass;";
				}
				text3 = string.Format(format, "__genArrAlarmClasses", array.Length - 1, "AlarmManager.");
				stringBuilder = new StringBuilder();
				for (int j = 0; j < array.Length; j++)
				{
					AlarmClassSTCodeGenerator alarmClassSTCodeGenerator = new AlarmClassSTCodeGenerator(array[j], base.Prefix, string.Empty, null);
					if (0 < j)
					{
						stringBuilder.AppendLine();
					}
					stringBuilder.AppendFormat("\t{0} : {1};", GetAlarmClassInstanceName(array[j]), alarmClassSTCodeGenerator.AlarmClassFbName);
				}
				text2 = stringBuilder.ToString();
			}
			stringBuilder.AppendLine("{implicit off}");
			string text4 = string.Empty;
			if (_storageObject != null && (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1))
			{
				text4 = string.Format("{0} : {1};", "gen_Storage", DatabaseFileAlarmStorageSTCodeGenerator.GetDatabaseFileAlarmStorageFbName(_storageObject.MetaObject.Name));
				text4 = $"{AttributeDataSourceIgnore}{text4}";
			}
			string text5 = string.Empty;
			string text6 = string.Empty;
			if (CompilerVersions.GE_V35_8 && 0 < _iCountAlarmsWithStorage)
			{
				text5 = string.Format("\r\n\t                        {{attribute '{0}'}}\r\n\t                        m_AlarmStorageQueue\t: ARRAY[0..{1}] OF {2};\r\n                        ", "DataSourceIgnore", _iCountAlarmsWithStorage - 1, _libraryIdentifiers.AlarmStorageRow);
				if (0 < _iMaxCountLatchVariables)
				{
					text6 = string.Format("\r\n\t                            {{attribute '{0}'}}\r\n\t                            m_aLatchVariables : ARRAY [0..{1}] OF ARRAY [1..{2}] OF {3};\r\n                            ", "DataSourceIgnore", _iCountAlarmsWithStorage - 1, _iMaxCountLatchVariables, _libraryIdentifiers.LatchVariable);
				}
			}
			return string.Format("{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} EXTENDS {3}StandardAlarmConfiguration IMPLEMENTS {3}IAlarmConfiguration\r\n{{implicit off}}\r\nVAR_INPUT\r\n{4}\r\n\tm_bExistsAlarmStorage : BOOL := {9};\r\nEND_VAR\r\nVAR\r\n{5}\r\ngen_Arr : ARRAY[0..{6}] OF {3}IAlarmGroup;\r\n{7}\r\n{8}\r\n{10}\r\n{11}\r\nEND_VAR\r\n", base.AttributeDataSourceLanguageModelProvider, _alarmConfigurationObject.MessageGuidPragma, AlarmConfigurationFbName, "AlarmManager.", text2, text, _alarmGroups.Length - 1, text3, text4, _storageObject != null, text5, text6);
		}
	}

	private string FbImplementation => $"{_alarmConfigurationObject.MessageGuidPragma};\n";

	private string MethodFbInitDeclaration
	{
		get
		{
			string arg = string.Empty;
			if (CompilerVersions.GE_V35_8)
			{
				arg = "VAR i : INT; END_VAR";
			}
			return string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tbInitRetains : BOOL;\r\n\tbInCopyCode : BOOL;\r\nEND_VAR\r\n{2}", _alarmConfigurationObject.MessageGuidPragma, "FB_Init", arg);
		}
	}

	private string MethodFbInitImplementation
	{
		get
		{
			//IL_02c9: Unknown result type (might be due to invalid IL or missing references)
			//IL_02ce: Invalid comparison between I4 and Unknown
			StringBuilder stringBuilder = new StringBuilder();
			string text = null;
			bool flag = !base.CodegenerationForDataSource || CompilerVersions.LT_V35_1;
			string enumName = _alarmGroupEnumGenerator.EnumName;
			for (int i = 0; i < _alarmGroups.Length; i++)
			{
				if (0 < i)
				{
					stringBuilder.AppendLine();
				}
				text = AlarmGroupSTCodeGenerator.GetAlarmGroupFbInstanceName(_alarmGroups[i].MetaObject.Name);
				stringBuilder.AppendFormat("\tgen_Arr[{0}.{1}] := {2};", enumName, _alarmGroupEnumGenerator.GetEnumMemberName((IAlarmGroupObject)(object)_alarmGroups[i]), text);
				if (CompilerVersions.GE_V35_9_50)
				{
					stringBuilder.AppendFormat("  {{IF defined(variable:_ALARMMANAGER_VERSION_LARGEROREQUAL_3_5_9_50_)}}\r\n\t                                            {0}.SetID({1}.{2});\r\n                                            {{END_IF}}\r\n                                        ", text, enumName, _alarmGroupEnumGenerator.GetEnumMemberName((IAlarmGroupObject)(object)_alarmGroups[i]));
				}
				bool flag2 = false;
				IAlarmStorageObject val = null;
				try
				{
					val = _alarmGroups[i].GetAlarmStorage(_alarmGroups[i].MetaObject.ProjectHandle);
				}
				catch (AlarmStorageNotFoundException)
				{
					flag2 = true;
					stringBuilder.Append(_alarmGroups[i].MessageGuidPragma);
					stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)126));
					stringBuilder.AppendLine(Utils.GetCompileErrorPragma(Strings.AlarmStorageObjectNotFound_Error));
				}
				if (val == null)
				{
					if (flag2)
					{
						continue;
					}
					int projectHandle = _alarmGroups[i].MetaObject.ProjectHandle;
					IAlarm[] alarms = _alarmGroups[i].Alarms;
					bool flag3 = false;
					string arg = null;
					if (alarms != null)
					{
						for (int j = 0; j < alarms.Length; j++)
						{
							if (flag3)
							{
								break;
							}
							try
							{
								IAlarmClassObject alarmClass = alarms[j].GetAlarmClass(projectHandle);
								flag3 = alarmClass != null && alarmClass.Archiving;
								arg = alarms[j].ID;
							}
							catch (AlarmClassNotFoundException)
							{
							}
						}
					}
					if (flag3)
					{
						stringBuilder.Append(_alarmGroups[i].MessageGuidPragma);
						stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)126));
						stringBuilder.AppendLine(Utils.GetCompileErrorPragma(string.Format(Strings.NoAlarmStorageConfigured_Error, _alarmGroups[i].MetaObject.Name, arg)));
					}
				}
				else if (flag)
				{
					if (_storageObject == null)
					{
						stringBuilder.Append(_alarmGroups[i].MessageGuidPragma);
						stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)126));
						stringBuilder.AppendLine(Utils.GetCompileErrorPragma(Strings.AlarmStorageObjectNotFound_Error));
					}
					else
					{
						stringBuilder.AppendFormat("\t{0}.m_itfAlarmStorage := {1};", text, "gen_Storage");
					}
				}
			}
			string text2 = stringBuilder.ToString();
			StringBuilder stringBuilder2 = new StringBuilder();
			for (int k = 0; k < _alarmGroups.Length; k++)
			{
				if (_alarmGroups[k].Alarms == null)
				{
					continue;
				}
				int num = -1;
				int num2 = -1;
				IAlarm[] alarms2 = _alarmGroups[k].Alarms;
				text = AlarmGroupSTCodeGenerator.GetAlarmGroupFbInstanceName(_alarmGroups[k].MetaObject.Name);
				for (int l = 0; l < alarms2.Length; l++)
				{
					IObservationType observationType = alarms2[l].ObservationType;
					int num3 = 0;
					string empty = string.Empty;
					if (observationType != null)
					{
						if (6 == (int)observationType.Type)
						{
							num2++;
							num3 = num2;
							empty = "gen_ArrAllEvents";
						}
						else
						{
							num++;
							num3 = num;
							empty = "gen_ArrAllAlarms";
						}
						stringBuilder2.AppendFormat("\t{0}{1}[{2}] := ADR({3}.{4}[{5}]);", "gen_Arr", _alarmGroups[k].MetaObject.Name, l, text, empty, num3);
						stringBuilder2.AppendLine();
					}
				}
			}
			AlarmClassObject[] array = DetermineUsedAlarmClasses(_alarmConfigurationObject.MetaObject.ProjectHandle);
			if (array != null)
			{
				stringBuilder2.AppendLine("{implicit on}");
				for (int m = 0; m < array.Length; m++)
				{
					if (0 < m)
					{
						stringBuilder2.AppendLine();
					}
					string format = "\t__genArrAlarmClasses[{0}] := ADR({1});";
					if (CompilerVersions.GE_V35_10)
					{
						format = "\t__genArrAlarmClasses[{0}] :={1};";
					}
					stringBuilder2.AppendFormat(format, m, GetAlarmClassInstanceName(array[m]));
				}
				stringBuilder2.AppendLine("\tm_paitfAlarmClasses := ADR(__genArrAlarmClasses);");
				stringBuilder2.AppendFormat("\tm_iCountAlarmClasses := {0};", array.Length);
				stringBuilder2.AppendLine();
				stringBuilder2.AppendLine("{implicit off}");
			}
			string text3 = string.Empty;
			if (!CompilerVersions.GE_V35)
			{
				text3 = $"{{warning '{Strings.OnlyPreview_Warning}' show_compile}}\n";
			}
			string text4 = string.Empty;
			string text5 = string.Empty;
			if (CompilerVersions.GE_V35_8 && 0 < _iCountAlarmsWithStorage)
			{
				text4 = string.Format("\r\n                            {0}.g_AlarmStorageQueue._paQueue := ADR(m_AlarmStorageQueue);\r\n                            {0}.g_AlarmStorageQueue._iQueueSize := {1};\r\n                            ", _libraryIdentifiers.AlarmGlobals, _iCountAlarmsWithStorage);
				if (0 < _iMaxCountLatchVariables)
				{
					text5 = $"\r\n                                FOR i := 0 TO {_iCountAlarmsWithStorage - 1} DO\r\n\t                                m_AlarmStorageQueue[i].pLatchVariables := ADR(m_aLatchVariables[i]);\r\n\t                                m_AlarmStorageQueue[i].usiCountLatchVariables := {_iMaxCountLatchVariables};\r\n                                END_FOR\r\n                                ";
				}
			}
			return string.Format("{0}{1}\r\n\tm_paitfAlarmGroups := ADR(gen_Arr);\r\n\tm_iCountAlarmGroups := {2};\r\n\t{3}AlarmGlobals.g_AlarmHandler.RegisterAlarmConfiguration(THIS^);\r\n\t{4}\r\n\t{5}{6}{7}", _alarmConfigurationObject.MessageGuidPragma, text2, _alarmGroups.Length, "AlarmManager.", stringBuilder2, text3, text4, text5);
		}
	}

	private string MethodFbReinitDeclaration => string.Format("{0}METHOD {1} : BOOL", _alarmConfigurationObject.MessageGuidPragma, "FB_Reinit");

	private string MethodFbReinitImplementation
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("FB_Init(FALSE, FALSE);");
			if (CompilerVersions.GE_V35_10)
			{
				lStringBuilder.AppendLine();
				lStringBuilder.AppendLine($"{_libraryIdentifiers.AlarmGlobals}.g_xMetaDataFileCreated := FALSE;");
			}
			return lStringBuilder.ToString();
		}
	}

	private string MethodFbExitDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tbInCopyCode : BOOL;\r\nEND_VAR", _alarmConfigurationObject.MessageGuidPragma, "FB_Exit");

	private string MethodFbExitImplementation
	{
		get
		{
			string arg = string.Empty;
			if (CompilerVersions.GE_V35_10)
			{
				arg = "AlarmManager.";
			}
			return $"{{IF defined(variable:_ALARMMANAGER_VERSION_LARGEROREQUAL_3_5_6_0_)}}\r\n                        {arg}AlarmGlobals.g_AlarmHandler.UnregisterAlarmConfiguration(THIS^);\r\n                    {{END_IF}}\r\n                ";
		}
	}

	private string MethodGetStorageDeclaration => string.Format("{0}METHOD {1} : {2}IDatabaseFileAlarmStorage\r\n", _alarmConfigurationObject.MessageGuidPragma, "GetStorage", "AlarmManager.");

	private string MethodGetStorageImplementation
	{
		get
		{
			string result = string.Empty;
			if (_storageObject != null)
			{
				result = string.Format("{0} := {1};", "GetStorage", "gen_Storage");
			}
			return result;
		}
	}

	private string MethodHasStorageDeclaration => string.Format("{0}METHOD {1} : BOOL\r\n", _alarmConfigurationObject.MessageGuidPragma, "HasStorage");

	private string MethodHasStorageImplementation => string.Format("{0} := m_bExistsAlarmStorage;", "HasStorage");

	private string MethodRegisterVariablesDeclaration => string.Format("{0}METHOD {1}\r\n", _alarmConfigurationObject.MessageGuidPragma, "RegisterVariables");

	private string MethodRegisterVariablesImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine("{IF defined (variable:g_Datasources)}");
			stringBuilder.AppendLine(" g_Datasources.BeginDataConfiguration(TRUE);");
			foreach (string item in DetermineReferencedVariables())
			{
				stringBuilder.AppendLine($"   g_Datasources.UseData(ADR('{item}'));");
			}
			stringBuilder.AppendLine(" g_Datasources.EndDataConfiguration();");
			stringBuilder.AppendLine("{END_IF}");
			return stringBuilder.ToString();
		}
	}

	internal static string AlarmConfigurationGvlName => string.Format("{0}_GVL", "__Alm_");

	internal static string AlarmConfigurationGlobalInstance => "g_inst";

	private string AttributeDataSourceExtensionProvider
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}' := 'C3451056-3EA6-4499-8363-7BEDCD54174F'}}", "DataSourceExtensionProvider");
			}
			return result;
		}
	}

	private string AttributeDataSourceHiddenItem
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "DataSourceHiddenItem");
			}
			return result;
		}
	}

	private string AttributeAlarmConfiguration
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "AlarmConfiguration");
			}
			return result;
		}
	}

	private string AttributeDataSourceIgnore
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "DataSourceIgnore");
			}
			return result;
		}
	}

	private string AttributeDataSourceForceSignature
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "DataSourceForceSignature");
			}
			return result;
		}
	}

	private string GvlDeclaration => $"VAR_GLOBAL\r\n\t{{implicit on}}\r\n    {AttributeDataSourceHiddenItem}\r\n    {AttributeDataSourceExtensionProvider}\r\n\t{AlarmConfigurationGlobalInstance} : {AlarmConfigurationFbName};\r\n\t{{implicit off}}\r\nEND_VAR";

	internal AlarmConfigurationSTCodeGenerator(AlarmConfigurationObject alarmConfigurationObject, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
		: base(stPrefix, stAppPath, (IObject)(object)alarmConfigurationObject, dutMembers)
	{
		_alarmConfigurationObject = alarmConfigurationObject;
		_libraryIdentifiers = new NamespacePrefixedLibraryIdentifiers();
		int projectHandle = _alarmConfigurationObject.MetaObject.ProjectHandle;
		Guid objectGuid = alarmConfigurationObject.MetaObject.ObjectGuid;
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(projectHandle, typeof(IAlarmGroupObject), objectGuid);
		if (allObjects.Count == 0)
		{
			_alarmGroups = new AlarmGroupObject[0];
		}
		else
		{
			_alarmGroups = new AlarmGroupObject[allObjects.Count];
			for (int i = 0; i < allObjects.Count; i++)
			{
				_alarmGroups[i] = (AlarmGroupObject)(object)allObjects[i];
			}
		}
		allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(projectHandle, typeof(IDatabaseFileAlarmStorageObject), objectGuid);
		if (1 == allObjects.Count)
		{
			_storageObject = allObjects[0] as DatabaseFileAlarmStorageObject;
		}
		IAlarmClassObject[] array = null;
		allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(projectHandle, typeof(IAlarmClassObject), objectGuid);
		if (allObjects.Count == 0)
		{
			array = (IAlarmClassObject[])(object)new AlarmClassObject[0];
		}
		else
		{
			array = (IAlarmClassObject[])(object)new AlarmClassObject[allObjects.Count];
			for (int j = 0; j < allObjects.Count; j++)
			{
				array[j] = (IAlarmClassObject)(object)(AlarmClassObject)(object)allObjects[j];
			}
		}
		if (CompilerVersions.GE_V35_8)
		{
			_iCountAlarmsWithStorage = 0;
			_iMaxCountLatchVariables = 0;
			for (int k = 0; k < _alarmGroups.Length; k++)
			{
				if (_alarmGroups[k].GetAlarmStorage(projectHandle) == null)
				{
					continue;
				}
				IAlarm[] alarms = _alarmGroups[k].Alarms;
				if (alarms == null)
				{
					continue;
				}
				for (int l = 0; l < alarms.Length; l++)
				{
					try
					{
						if (alarms[l].GetAlarmClass(projectHandle).Archiving)
						{
							_iCountAlarmsWithStorage++;
						}
						int val = 2;
						IAlarm obj = alarms[l];
						IAlarm3 val2 = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
						if (val2 != null)
						{
							val = val2.CountLatchVariables;
						}
						_iMaxCountLatchVariables = Math.Max(_iMaxCountLatchVariables, val);
					}
					catch (AlarmClassNotFoundException)
					{
					}
				}
			}
		}
		_alarmGroupEnumGenerator = new AlarmGroupEnumGenerator(alarmConfigurationObject, _alarmGroups, base.Prefix);
		_alarmGroupInternalEnumGenerator = new AlarmGroupInternalEnumGenerator(alarmConfigurationObject, _alarmGroups, base.Prefix);
		_alarmClassInternalEnumGenerator = new AlarmClassInternalEnumGenerator(alarmConfigurationObject, array, base.Prefix);
	}

	private ICollection<string> DetermineReferencedVariables()
	{
		List<string> list = new List<string>();
		List<string> list2 = new List<string>();
		AlarmClassObject[] array = DetermineUsedAlarmClasses(_alarmConfigurationObject.MetaObject.ProjectHandle);
		if (array != null && array.Length != 0)
		{
			for (int i = 0; i < array.Length; i++)
			{
				list2.AddRange(array[i].DetermineExpressions());
			}
		}
		if (_alarmGroups != null && _alarmGroups.Length != 0)
		{
			for (int j = 0; j < _alarmGroups.Length; j++)
			{
				list2.AddRange(_alarmGroups[j].DetermineExpressions());
			}
		}
		if (0 < list2.Count)
		{
			Dictionary<string, object> dictionary = new Dictionary<string, object>(StringComparer.OrdinalIgnoreCase);
			foreach (string item in list2)
			{
				foreach (IExpression item2 in APEnvironment.CreateExpressionFinder().FindVariableAccesses(item, true))
				{
					string key = ((IExprement)item2).ToString();
					if (!dictionary.ContainsKey(key))
					{
						dictionary.Add(key, null);
					}
				}
			}
			list.AddRange(dictionary.Keys);
			list.Sort();
		}
		return list;
	}

	private AlarmClassObject[] DetermineUsedAlarmClasses(int iProjectHandle)
	{
		if (_usedAlarmClasses == null)
		{
			Guid objectGuid = _alarmConfigurationObject.MetaObject.ObjectGuid;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iProjectHandle, typeof(IAlarmClassObject), objectGuid);
			Dictionary<Guid, AlarmClassObject> dictionary = new Dictionary<Guid, AlarmClassObject>();
			Dictionary<string, AlarmClassObject> dictionary2 = new Dictionary<string, AlarmClassObject>();
			Dictionary<AlarmClassObject, object> dictionary3 = new Dictionary<AlarmClassObject, object>();
			for (int i = 0; i < allObjects.Count; i++)
			{
				AlarmClassObject alarmClassObject = (AlarmClassObject)(object)allObjects[i];
				dictionary.Add(alarmClassObject.MetaObject.ObjectGuid, alarmClassObject);
				dictionary2.Add(alarmClassObject.MetaObject.Name, alarmClassObject);
			}
			if (0 < dictionary.Count)
			{
				new Hashtable();
				if (_alarmGroups != null)
				{
					for (int j = 0; j < _alarmGroups.Length; j++)
					{
						IAlarm[] alarms = _alarmGroups[j].Alarms;
						if (alarms == null)
						{
							continue;
						}
						for (int k = 0; k < alarms.Length; k++)
						{
							if (alarms[k] is Alarm alarm)
							{
								AlarmClassObject value = null;
								NameGuidReference alarmClassReference = alarm.AlarmClassReference;
								if (alarmClassReference != null && !dictionary.TryGetValue(alarmClassReference.Guid, out value))
								{
									dictionary2.TryGetValue(alarmClassReference.Name, out value);
								}
								if (value != null && !dictionary3.ContainsKey(value))
								{
									dictionary3.Add(value, null);
								}
							}
						}
					}
				}
			}
			List<AlarmClassObject> list = new List<AlarmClassObject>();
			list.AddRange(dictionary3.Keys);
			list.Sort(new AlarmClassComparer());
			_usedAlarmClasses = list.ToArray();
		}
		return _usedAlarmClasses;
	}

	protected override string GenerateLanguageModel(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", AlarmConfigurationFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(AttributeDataSourceForceSignature);
			xmlTextWriter.WriteString(base.AttributeDataSourceIgnoreParent);
			xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
			xmlTextWriter.WriteRaw(FbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(FbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.MethodFB_InitGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "FB_Init");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
			xmlTextWriter.WriteRaw(MethodFbInitDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodFbInitImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (CompilerVersions.GE_V35_6)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.MethodFB_ReinitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "FB_Reinit");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
				xmlTextWriter.WriteRaw(MethodFbReinitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodFbReinitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.MethodFB_ExitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "FB_Exit");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
				xmlTextWriter.WriteRaw(MethodFbExitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodFbExitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.MethodGetStorageGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetStorage");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
				xmlTextWriter.WriteRaw(MethodGetStorageDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetStorageImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (CompilerVersions.GE_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.MethodHasStorageGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "HasStorage");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
				xmlTextWriter.WriteRaw(MethodHasStorageDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodHasStorageImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (CompilerVersions.GE_V35_10)
			{
				Guid guid = PLUGIN_GUID.CreateNameBasedGuid(_alarmConfigurationObject.MetaObject.ObjectGuid, "RegisterVariables");
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", guid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmConfigurationObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "RegisterVariables");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
				xmlTextWriter.WriteRaw(MethodRegisterVariablesDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodRegisterVariablesImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteRaw(_alarmGroupEnumGenerator.GenerateCode(codeTables));
			if (CompilerVersions.GE_V35_3)
			{
				xmlTextWriter.WriteRaw(_alarmGroupInternalEnumGenerator.GenerateCode(codeTables));
				xmlTextWriter.WriteRaw(_alarmClassInternalEnumGenerator.GenerateCode(codeTables));
			}
			xmlTextWriter.WriteStartElement("global-interface");
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.GVLGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", AlarmConfigurationGvlName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString($"{{attribute '{CompileAttributes.ATTRIBUTE_SIGNATURE_FLAG}' := '{1107296256L}'}}");
			xmlTextWriter.WriteString(AttributeAlarmConfiguration);
			xmlTextWriter.WriteString(AttributeDataSourceExtensionProvider);
			xmlTextWriter.WriteString(AttributeDataSourceForceSignature);
			xmlTextWriter.WriteString(Utils.AttributeGeneratedIfNecessary);
			xmlTextWriter.WriteString(GvlDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}

	internal static string GetAlarmClassInstanceName(AlarmClassObject alarmClass)
	{
		if (alarmClass == null || alarmClass.MetaObject == null)
		{
			return "";
		}
		return $"gen_Inst_{alarmClass.MetaObject.Name}_AlarmClass";
	}
}
