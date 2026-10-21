using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.LibraryIdentifiers;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmGroupSTCodeGenerator : AbstractDataSourceLanguageModelProvider
{
	private delegate void SingleLatchVarDelegate(int iAlarmIndex, int iLatchVarIndex, StringBuilder sb);

	private delegate void LatchVarArrayDelegate(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb);

	private delegate void SingleMessageDelegate(int iAlarmIndex, int iMessageIndex, StringBuilder sb);

	private delegate void MessageArrayDelegate(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb);

	private class AlarmInfo
	{
		private string _stArrayName;

		private int _iIndex;

		internal string ArrayName => _stArrayName;

		internal int Index => _iIndex;

		internal AlarmInfo(string stArrayName, int iIndex)
		{
			_stArrayName = stArrayName;
			_iIndex = iIndex;
		}
	}

	private const string METHOD_IS_DEACTIVATED = "IsDeactivated";

	private const string METHOD_GET_ALARMS = "GetAlarms";

	private const string METHOD_GET_EVENTS = "GetEvents";

	private const string METHOD_SET_ACTIVE_ALARM = "SetActiveAlarm";

	private const string METHOD_SET_ACTIVE_ALARM_COUNT = "SetActiveAlarmCount";

	private const string METHOD_GET_VALUE_PROVIDER = "GetValueProvider";

	private const string METHOD_GET_TEXTLIST_NAME = "GetTextListName";

	private const string METHOD_RAISE_EVENT = "RaiseEvent";

	private const string METHOD_GET_NAME = "GetName";

	private const string METHOD_GET_INTERNAL_ID = "GetInternalID";

	private const string METHOD_GET_STRING_ID = "GetStringID";

	private const string METHOD_GET_STRING_ID2 = "GetStringID2";

	private const string METHOD_FB_INIT = "FB_Init";

	private const string METHOD_FB_REINIT = "FB_Reinit";

	private const string METHOD_GET_TEXT_ID = "GetTextID";

	private const string EXACT_SIZE_ENSURING_MEMBER = "byExactSizeEnsuringByte";

	private AlarmGroupObject _alarmGroupObject;

	private ExpressionEvaluatorGenerator _expressionEvaluatorGenerator;

	private ChangeEvaluatorGenerator _changeEvaluatorGenerator;

	private DeactivatorGenerator _deactivatorGenerator;

	private ValueProviderGenerator _valueProviderGenerator;

	private AlarmEnumGenerator _alarmEnumGenerator;

	private InhibitOnlineChangeGenerator _inhibitOnlineChangeGenerator;

	private NamespacePrefixedLibraryIdentifiers _libraryIdentifiers;

	private string AlarmGroupFbName => GetAlarmGroupFbName(_alarmGroupObject.MetaObject.Name, base.PrefixForDataSource);

	private int AlarmCount
	{
		get
		{
			//IL_002d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0032: Invalid comparison between I4 and Unknown
			int num = 0;
			if (_alarmGroupObject.Alarms != null)
			{
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				for (int i = 0; i < alarms.Length; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					if (observationType != null && 6 != (int)observationType.Type)
					{
						num++;
					}
				}
			}
			return num;
		}
	}

	private int EventCount
	{
		get
		{
			//IL_002d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0032: Invalid comparison between I4 and Unknown
			int num = 0;
			if (_alarmGroupObject.Alarms != null)
			{
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				for (int i = 0; i < alarms.Length; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					if (observationType != null && 6 == (int)observationType.Type)
					{
						num++;
					}
				}
			}
			return num;
		}
	}

	private string FbDeclaration
	{
		get
		{
			//IL_0181: Unknown result type (might be due to invalid IL or missing references)
			//IL_0186: Unknown result type (might be due to invalid IL or missing references)
			//IL_0188: Unknown result type (might be due to invalid IL or missing references)
			//IL_01a7: Expected I4, but got Unknown
			int num = 0;
			if (_alarmGroupObject.Alarms != null)
			{
				num = _alarmGroupObject.Alarms.Length;
			}
			int alarmCount = AlarmCount;
			int eventCount = EventCount;
			string text = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				text = "{attribute 'DataSourceIgnore'}";
			}
			string text2 = string.Empty;
			if ((!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1) && _expressionEvaluatorGenerator.ContainsCode)
			{
				text2 = $"{{implicit on}}\r\n    {text}\r\n\tgen_exprEvaluator : {_expressionEvaluatorGenerator.ExpressionEvaluatorFbName};\r\n\t{{implicit off}}";
			}
			string text3 = string.Empty;
			if ((!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1) && _changeEvaluatorGenerator.ContainsCode)
			{
				text3 = $"{{implicit on}}\r\n    {text}\r\n\tgen_changeEvaluator : {_changeEvaluatorGenerator.ChangeEvaluatorFbName};\r\n\t{{implicit off}}";
			}
			string text4 = string.Empty;
			if ((!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1) && _deactivatorGenerator.ContainsCode)
			{
				text4 = $"{{implicit on}}\r\n    {text}\r\n\tgen_Deactivator : {_deactivatorGenerator.DeactivatorFbName};\r\n\t{{implicit off}}";
			}
			string text5 = string.Empty;
			if ((!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1) && _valueProviderGenerator.ContainsCode)
			{
				text5 = $"{{implicit on}}\r\n    {text}\r\n\tgen_ValueProvider : {_valueProviderGenerator.ValueProviderFbName};\r\n\t{{implicit off}}";
			}
			string text6 = string.Empty;
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				IAlarm[] array = null;
				if (0 < alarmCount)
				{
					array = _alarmGroupObject.Alarms;
					StringBuilder stringBuilder = new StringBuilder();
					for (int i = 0; i < array.Length; i++)
					{
						string text7 = null;
						IObservationType observationType = array[i].ObservationType;
						if (observationType == null)
						{
							continue;
						}
						ObservationType type = observationType.Type;
						switch ((int)type)
						{
						case 0:
						case 1:
						case 2:
						case 3:
						case 4:
							text7 = _libraryIdentifiers.ExpressionObservationType;
							break;
						case 5:
							text7 = _libraryIdentifiers.ChangeObservationType;
							break;
						}
						if (!string.IsNullOrEmpty(text7))
						{
							if (0 < stringBuilder.Length)
							{
								stringBuilder.AppendLine();
							}
							stringBuilder.Append(text);
							stringBuilder.Append($"\tgen_ObservationType{i + 1} : {text7};");
						}
					}
					text6 = stringBuilder.ToString();
				}
			}
			string textListNameAssignment = TextListNameAssignment;
			string text8 = string.Empty;
			string text9 = string.Empty;
			string text10 = string.Empty;
			if (0 < alarmCount)
			{
				text8 = string.Format("gen_ArrAllAlarms : ARRAY[0..{0}] OF {1}Alarm;", alarmCount - 1, "AlarmManager.");
			}
			if (0 < eventCount)
			{
				text9 = string.Format("gen_ArrAllEvents : ARRAY[0..{0}] OF {1}Alarm;", eventCount - 1, "AlarmManager.");
			}
			if (0 < num)
			{
				text10 = string.Format("gen_ArrAllAlarmsAndEvents : ARRAY[0..{0}] OF POINTER TO {1}Alarm;", num - 1, "AlarmManager.");
			}
			string text11 = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				if (base.CodegenerationForDataSource)
				{
					IDutEntryMember dutEntryMember = GetDutEntryMember("byExactSizeEnsuringByte");
					if (dutEntryMember != null)
					{
						text11 = $"{{attribute 'relative_offset' := '{dutEntryMember.GetOffset()}'}}\r\n";
					}
				}
				text11 += string.Format("{0} : BYTE;", "byExactSizeEnsuringByte");
			}
			string text12 = "IAlarmGroup";
			string text13 = string.Empty;
			string text14 = string.Empty;
			string text15 = string.Empty;
			if (CompilerVersions.GE_V35_8)
			{
				text12 = "IAlarmGroup2";
				IAlarm[] array2 = null;
				if (0 < num)
				{
					array2 = _alarmGroupObject.Alarms;
					StringBuilder stringBuilder2 = new StringBuilder();
					StringBuilder stringBuilder3 = new StringBuilder();
					for (int j = 0; j < array2.Length; j++)
					{
						ProcessLatchVariables(array2[j], j, stringBuilder2, SingleLatchVarDeclaration, LatchVarArrayDeclaration);
						ProcessMessages(array2[j], j, stringBuilder3, SingleMessageDeclaration, MessageArrayDeclaration);
					}
					text13 = stringBuilder2.ToString();
					text14 = stringBuilder3.ToString();
				}
				if (!base.CodegenerationForDataSource)
				{
					text15 = string.Format("\r\n                            {{implicit on}}\r\n                            {{attribute '{0}'}}\r\n\t                        gen_Instance_InhibitOnlineChange : {1};\r\n\t                        {{implicit off}}\r\n                        ", "DataSourceHiddenItem", _inhibitOnlineChangeGenerator.InhibitOnlineChangeFbName);
				}
			}
			return string.Format("\r\n{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} EXTENDS {3}AlarmGroup IMPLEMENTS {3}{18}\r\n{{implicit off}}\r\nVAR\r\n\tbInitialized : BOOL := FALSE;\r\n\t{4}\r\n\t{5}\r\n\tgenp_ArrActiveAlarms : ARRAY[0..{6}] OF POINTER TO {3}Alarm;\r\n\tiCountActiveAlarms : INT;\r\n{7}{8}{9}{10}{11}{12}{13}{14}{15}{16}{17}\r\nEND_VAR\r\n", base.AttributeDataSourceLanguageModelProvider, _alarmGroupObject.MessageGuidPragma, AlarmGroupFbName, "AlarmManager.", text8, text9, num - 1, text13, text14, text2, text6, text4, text3, text5, textListNameAssignment, text10, text15, text11, text12);
		}
	}

	private string FbImplementation => $"{_alarmGroupObject.MessageGuidPragma};\n";

	private string MethodFbReinitDeclaration => string.Format("{0}METHOD {1} : BOOL", _alarmGroupObject.MessageGuidPragma, "FB_Reinit");

	private string MethodFbReinitImplementation => "FB_Init(FALSE, FALSE);";

	private string MethodIsDeactivatedDeclaration => string.Format("{0}METHOD {1} : BOOL\n", _alarmGroupObject.MessageGuidPragma, "IsDeactivated");

	private string MethodIsDeactivatedImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			string deactivation = _alarmGroupObject.Deactivation;
			if (!string.IsNullOrEmpty(deactivation))
			{
				stringBuilder.AppendFormat("{0} := {1}{2};", "IsDeactivated", Utils.GetErrorPositionPragma((EditorPosition)101), deactivation);
			}
			return stringBuilder.ToString();
		}
	}

	private string MethodGetAlarmsDeclaration
	{
		get
		{
			string arg = string.Empty;
			if (CompilerVersions.GE_V35_9)
			{
				arg = $"{{attribute '{CompileAttributes.ATTRIBUTE_NO_PRECOMPILE_CHECKS}'}}";
			}
			return string.Format("{0}{1}METHOD GetAlarms : POINTER TO ARRAY [0..0] OF {2}Alarm\r\nVAR_OUTPUT\r\n\tiAlarmCount\t: INT;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, arg, "AlarmManager.");
		}
	}

	private string MethodGetAlarmsImplementation
	{
		get
		{
			//IL_004a: Unknown result type (might be due to invalid IL or missing references)
			//IL_004f: Invalid comparison between I4 and Unknown
			//IL_00fc: Unknown result type (might be due to invalid IL or missing references)
			//IL_0101: Unknown result type (might be due to invalid IL or missing references)
			//IL_0103: Unknown result type (might be due to invalid IL or missing references)
			//IL_0126: Expected I4, but got Unknown
			//IL_0141: Unknown result type (might be due to invalid IL or missing references)
			//IL_0146: Invalid comparison between I4 and Unknown
			int num = 0;
			string text = string.Empty;
			StringBuilder stringBuilder = null;
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				num = alarms.Length;
				Dictionary<string, AlarmInfo> dictionary = new Dictionary<string, AlarmInfo>();
				string text2 = null;
				int num2 = -1;
				int num3 = -1;
				for (int i = 0; i < num; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					int num4 = 0;
					if (observationType != null)
					{
						if (6 == (int)observationType.Type)
						{
							num3++;
							num4 = num3;
							text2 = "gen_ArrAllEvents";
						}
						else
						{
							num2++;
							num4 = num2;
							text2 = "gen_ArrAllAlarms";
						}
						dictionary.Add(alarms[i].ID, new AlarmInfo(text2, num4));
					}
				}
				string enumName = _alarmEnumGenerator.EnumName;
				stringBuilder = new StringBuilder();
				for (int j = 0; j < num; j++)
				{
					IObservationType observationType2 = alarms[j].ObservationType;
					if (observationType2 != null)
					{
						AlarmInfo alarmInfo = dictionary[alarms[j].ID];
						string text3 = null;
						AlarmClassObject alarmClass = null;
						string alarmClassAssignment = GetAlarmClassAssignment(alarms[j], alarmInfo.ArrayName, alarmInfo.Index, out alarmClass);
						ObservationType type = observationType2.Type;
						switch ((int)type)
						{
						case 0:
						case 1:
						case 2:
						case 3:
						case 4:
							text3 = "m_expressionEvaluator := gen_exprEvaluator";
							break;
						case 5:
							text3 = "m_itfChangeEvaluator := gen_changeEvaluator";
							break;
						case 6:
							if (alarmClass != null && 1 != (int)alarmClass.AcknowledgeMethod)
							{
								stringBuilder.Append(_alarmGroupObject.MessageGuidPragma);
								stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[j], (AlarmProperty)5));
								stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(Strings.EventNoACK_Error));
							}
							break;
						}
						if (0 < stringBuilder.Length)
						{
							stringBuilder.AppendLine();
						}
						string minPendingTimeAssignment = GetMinPendingTimeAssignment(alarms[j], alarmInfo.Index);
						string text4 = $"{enumName}.{_alarmEnumGenerator.GetEnumMemberName(alarms[j].ID)}";
						stringBuilder.AppendFormat("{0}[{1}].m_uiId := {2};\r\n\t{0}[{1}].m_udiId := {5};\r\n\t{0}[{1}].SetAlarmGroup(THIS^);\r\n\t{3}\r\n\t{4}\r\n\tgen_ArrAllAlarmsAndEvents[{6}] := ADR({0}[{1}]);", alarmInfo.ArrayName, alarmInfo.Index, text4, alarmClassAssignment, minPendingTimeAssignment, alarms[j].InternalID, j);
						if (!string.IsNullOrEmpty(text3) && (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1))
						{
							stringBuilder.AppendFormat("gen_ObservationType{0}.m_uiID := {1};\r\n\tgen_ObservationType{0}.{2};\r\n\t{3}[{4}].SetObservationType(gen_ObservationType{0});", j + 1, text4, text3, alarmInfo.ArrayName, alarmInfo.Index);
						}
						if (!string.IsNullOrEmpty(alarms[j].Deactivation) && (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1))
						{
							stringBuilder.AppendFormat("\r\n\t{0}[{1}].SetDeactivator(gen_Deactivator);", alarmInfo.ArrayName, alarmInfo.Index);
						}
						if (!string.IsNullOrEmpty(alarms[j].HigherPrioAlarm) && (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1))
						{
							AlarmInfo value = null;
							if (dictionary.TryGetValue(alarms[j].HigherPrioAlarm, out value))
							{
								stringBuilder.AppendFormat("\r\n\t{0}[{1}].SetHigherPrioAlarm({2}[{3}]);", alarmInfo.ArrayName, alarmInfo.Index, value.ArrayName, value.Index);
							}
						}
					}
					if (CompilerVersions.GE_V35_8)
					{
						ProcessLatchVariables(alarms[j], j, stringBuilder, SingleLatchVarImplementation, LatchVarArrayImplementation);
						ProcessMessages(alarms[j], j, stringBuilder, SingleMessageImplementation, MessageArrayImplementation);
					}
				}
				text = stringBuilder.ToString();
			}
			string text5 = string.Empty;
			if (0 < num)
			{
				text5 = "m_papAlarms := ADR(gen_ArrAllAlarmsAndEvents);";
			}
			stringBuilder = new StringBuilder();
			stringBuilder.Append($"{_alarmGroupObject.MessageGuidPragma}IF NOT bInitialized THEN\r\n\t{text}\r\n\t{text5}\r\n\tm_iCountAlarms := {num};\r\n\tbInitialized := TRUE;\r\nEND_IF\r\n");
			if (0 < AlarmCount)
			{
				stringBuilder.Append($"{_alarmGroupObject.MessageGuidPragma}GetAlarms := ADR(gen_ArrAllAlarms);\r\niAlarmCount := {AlarmCount};");
			}
			return stringBuilder.ToString();
		}
	}

	private string MethodGetEventsDeclaration => string.Format("{0}METHOD GetEvents : POINTER TO ARRAY [0..0] OF {1}Alarm\r\nVAR_OUTPUT\r\n\tiEventCount\t: INT;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "AlarmManager.");

	private string MethodGetEventsImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			if (0 < EventCount)
			{
				stringBuilder.Append($"{_alarmGroupObject.MessageGuidPragma}GetEvents := ADR(gen_ArrAllEvents);\r\niEventCount := {EventCount};");
			}
			return stringBuilder.ToString();
		}
	}

	private string MethodSetActiveAlarmDeclaration => string.Format("{0}METHOD SetActiveAlarm\r\nVAR_INPUT\r\n\tiIndex : INT;\r\n\tpAlarm : POINTER TO {1}Alarm;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "AlarmManager.");

	private string MethodSetActiveAlarmImplementation => $"{_alarmGroupObject.MessageGuidPragma}genp_ArrActiveAlarms[iIndex] := pAlarm;";

	private string MethodSetActiveAlarmCountDeclaration => string.Format("{0}METHOD SetActiveAlarmCount\r\nVAR_INPUT\r\n\tiCount\t: INT;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "AlarmManager.");

	private string MethodSetActiveAlarmCountImplementation => $"{_alarmGroupObject.MessageGuidPragma}iCountActiveAlarms := iCount;";

	private string MethodFbInitDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tbInitRetains : BOOL;\r\n\tbInCopyCode : BOOL;\r\nEND_VAR", _alarmGroupObject.MessageGuidPragma, "FB_Init");

	private string MethodFbInitImplementation => "IF bInCopyCode THEN bInitialized := FALSE; iCountActiveAlarms := 0; END_IF";

	private string MethodGetValueProviderDeclaration => string.Format("{0}METHOD GetValueProvider : {1}IValueProvider\r\n", _alarmGroupObject.MessageGuidPragma, "AlarmManager.");

	private string MethodGetValueProviderImplementation
	{
		get
		{
			if (_valueProviderGenerator.ContainsCode)
			{
				return "GetValueProvider := gen_ValueProvider;";
			}
			return ";";
		}
	}

	private string MethodGetTextListNameDeclaration => string.Format("{0}METHOD {1} : POINTER TO STRING\n", _alarmGroupObject.MessageGuidPragma, "GetTextListName");

	private string MethodGetTextListNameImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			stringBuilder.AppendFormat("{0} := ADR(stTextList);", "GetTextListName");
			return stringBuilder.ToString();
		}
	}

	private string MethodRaiseEventDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tevent : {2}AlarmEvent;\r\nEND_VAR\r\nVAR\r\n\tpAlarm : POINTER TO {2}Alarm;\r\n\tvalueProvider : {2}IValueProvider;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "RaiseEvent", "AlarmManager.");

	private string MethodRaiseEventImplementation
	{
		get
		{
			//IL_004b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0050: Invalid comparison between I4 and Unknown
			StringBuilder stringBuilder = new StringBuilder();
			_ = string.Empty;
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				int num = -1;
				string enumName = _alarmEnumGenerator.EnumName;
				int num2 = alarms.Length;
				for (int i = 0; i < num2; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					if (observationType != null && 6 == (int)observationType.Type)
					{
						if (stringBuilder.Length == 0)
						{
							stringBuilder.AppendLine("CASE event.uiAlarmID OF");
						}
						num++;
						stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)1));
						stringBuilder.AppendLine($"{enumName}.{_alarmEnumGenerator.GetEnumMemberName(alarms[i].ID)} : ");
						stringBuilder.AppendLine($"\tpAlarm := ADR(gen_ArrAllEvents[{num}]);");
					}
				}
				if (0 < stringBuilder.Length)
				{
					stringBuilder.AppendLine("END_CASE;");
					string value = string.Format("IF pAlarm <> {0}AlarmConstants.NULL THEN\r\n\tIF NOT pAlarm^.IsDeactivated() THEN\r\n\t\tgenp_ArrActiveAlarms[iCountActiveAlarms] := pAlarm;\r\n\t\tiCountActiveAlarms := iCountActiveAlarms + 1;\r\n\t\tRaiseEvent := TRUE;\r\n\t\tpAlarm^.SetState({0}AlarmState.Active, {0}AlarmStateTransition.Activate);\r\n\t\tpAlarm^.SetTimestamp(event.liPutIntoEventQueueAt, {0}AlarmState.Active, {0}AlarmStateTransition.Activate);\r\n\t\tvalueProvider := GetValueProvider();\r\n\t\tpAlarm^.RetrieveLatchVar1Value(valueProvider);\r\n\t\tpAlarm^.RetrieveLatchVar2Value(valueProvider);\r\n\tEND_IF\r\nEND_IF", "AlarmManager.");
					if (CompilerVersions.GE_V35_5)
					{
						stringBuilder.AppendLine("{IF defined(pou:AlarmManager.RaiseOrUpdateEvent)}");
						int num3 = 0;
						if (_alarmGroupObject.Alarms != null)
						{
							num3 = _alarmGroupObject.Alarms.Length;
						}
						stringBuilder.AppendLine($"RaiseEvent := AlarmManager.RaiseOrUpdateEvent(\r\n                                pAlarm                  := pAlarm,\r\n                                liPutIntoEventQueueAt   := event.liPutIntoEventQueueAt,\r\n                                papActiveAlarms         := ADR(genp_ArrActiveAlarms),\r\n                                iCountAlarmsAndEvents   := {num3},\r\n                                itfValueProvider        := GetValueProvider(),\r\n                                iCountActiveAlarms      := iCountActiveAlarms\r\n                            );");
						stringBuilder.AppendLine("{ELSE}");
						stringBuilder.AppendLine(value);
						stringBuilder.AppendLine("{END_IF}");
					}
					else
					{
						stringBuilder.Append(value);
					}
				}
			}
			return stringBuilder.ToString();
		}
	}

	private string MethodGetNameDeclaration => string.Format("{0}METHOD {1} : STRING", _alarmGroupObject.MessageGuidPragma, "GetName");

	private string MethodGetNameImplementation => string.Format("{0}{1} := '{2}';", _alarmGroupObject.MessageGuidPragma, "GetName", _alarmGroupObject.MetaObject.Name);

	private string MethodGetInternalIDDeclaration => string.Format("{0}METHOD {1} : UDINT\n", _alarmGroupObject.MessageGuidPragma, "GetInternalID");

	private string MethodGetInternalIDImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)101));
			stringBuilder.AppendFormat("{0} := {1};", "GetInternalID", _alarmGroupObject.InternalID);
			return stringBuilder.ToString();
		}
	}

	private string MethodGetStringIDDeclaration => string.Format("{0}METHOD {1} : STRING\r\nVAR_INPUT\r\n\tuiID : {2}{3};\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "GetStringID", "AlarmManager.", "ALARM_ID");

	private string MethodGetStringIDImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			stringBuilder.AppendLine("CASE uiID OF");
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				string enumName = _alarmEnumGenerator.EnumName;
				for (int i = 0; i < alarms.Length; i++)
				{
					stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)1));
					stringBuilder.AppendLine(string.Format("{0}.{1} : {2} := '{3}'; ", enumName, _alarmEnumGenerator.GetEnumMemberName(alarms[i].ID), "GetStringID", alarms[i].ID));
				}
			}
			stringBuilder.AppendLine("END_CASE;");
			return stringBuilder.ToString();
		}
	}

	private string MethodGetTextIDDeclaration => string.Format("{0}METHOD {1} : STRING\r\nVAR_INPUT\r\n\tuiID : {2}{3};\r\n    iWhichMessage : INT;\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "GetTextID", "AlarmManager.", "ALARM_ID");

	private string MethodGetTextIDImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			stringBuilder.AppendLine("CASE uiID OF");
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				string enumName = _alarmEnumGenerator.EnumName;
				for (int i = 0; i < alarms.Length; i++)
				{
					IAlarm obj = alarms[i];
					IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
					if (val == null || 1 >= val.CountMessages)
					{
						continue;
					}
					StringBuilder stringBuilder2 = new StringBuilder();
					for (int j = 2; j <= val.CountMessages; j++)
					{
						string messageID = val.GetMessageID(j);
						if (!string.IsNullOrEmpty(messageID))
						{
							stringBuilder2.AppendFormat("{0} : GetTextID := '{1}';", j, messageID);
						}
					}
					string text = stringBuilder2.ToString();
					if (!string.IsNullOrEmpty(text))
					{
						stringBuilder.AppendFormat("{0}.{1}:\r\n\t\t                                CASE iWhichMessage OF\r\n\t\t\t                                {2}\r\n\t\t                                END_CASE;", enumName, _alarmEnumGenerator.GetEnumMemberName(alarms[i].ID), text);
					}
				}
			}
			stringBuilder.AppendLine("END_CASE;");
			return stringBuilder.ToString();
		}
	}

	private string MethodGetStringID2Declaration => string.Format("{0}METHOD {1} : STRING\r\nVAR_INPUT\r\n\tudiAlarmID      : UDINT;\r\n\tiWhichMessage   : INT;\r\nEND_VAR\r\nVAR_OUTPUT\r\n\tsTextID\t\t\t: STRING;\r\nEND_VAR", _alarmGroupObject.MessageGuidPragma, "GetStringID2");

	private string MethodGetStringID2Implementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				stringBuilder.AppendLine("CASE udiAlarmID OF");
				for (int i = 0; i < alarms.Length; i++)
				{
					stringBuilder.AppendLine(string.Format("{0} : {1} := '{2}';", alarms[i].InternalID, "GetStringID2", alarms[i].ID));
				}
				stringBuilder.AppendLine("END_CASE;");
				stringBuilder.AppendLine("CASE iWhichMessage OF");
				stringBuilder.AppendLine("1 : CASE udiAlarmID OF");
				for (int j = 0; j < alarms.Length; j++)
				{
					stringBuilder.AppendLine($"{alarms[j].InternalID} : sTextID := '{alarms[j].ID}';");
				}
				stringBuilder.AppendLine("    END_CASE;");
				if (alarms.Length != 0)
				{
					IAlarm obj = alarms[0];
					IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
					if (val != null)
					{
						int countMessages = val.CountMessages;
						if (1 < countMessages)
						{
							for (int k = 2; k <= countMessages; k++)
							{
								stringBuilder.AppendLine($"{k} : CASE udiAlarmID OF");
								for (int l = 0; l < alarms.Length; l++)
								{
									IAlarm obj2 = alarms[l];
									val = (IAlarm3)(object)((obj2 is IAlarm3) ? obj2 : null);
									if (val != null)
									{
										stringBuilder.AppendLine($"{alarms[l].InternalID} : sTextID := '{val.GetMessageID(k)}';");
									}
								}
								stringBuilder.AppendLine("    END_CASE;");
							}
						}
					}
				}
				stringBuilder.AppendLine("END_CASE;");
			}
			return stringBuilder.ToString();
		}
	}

	private string TextListNameAssignment
	{
		get
		{
			//IL_0034: Expected O, but got Unknown
			StringBuilder stringBuilder = new StringBuilder();
			string text = string.Empty;
			int num = 1;
			try
			{
				ITextListObject textList = _alarmGroupObject.TextList;
				if (textList != null)
				{
					text = ((IObject)textList).MetaObject.Name;
					num = text.Length;
				}
			}
			catch (TextListNotFoundException val)
			{
				TextListNotFoundException val2 = val;
				string stErrMsg = string.Format(Strings.TextListNotFound_Error, val2.TextListName);
				stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(stErrMsg));
			}
			stringBuilder.AppendFormat("stTextList : STRING({0}) := '{1}';", num, text);
			return stringBuilder.ToString();
		}
	}

	internal AlarmGroupSTCodeGenerator(AlarmGroupObject alarmGroupObject, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
		: base(stPrefix, stAppPath, (IObject)(object)alarmGroupObject, dutMembers)
	{
		_alarmGroupObject = alarmGroupObject;
		_alarmEnumGenerator = new AlarmEnumGenerator(alarmGroupObject, stPrefix);
		_expressionEvaluatorGenerator = new ExpressionEvaluatorGenerator(alarmGroupObject, _alarmEnumGenerator);
		_changeEvaluatorGenerator = new ChangeEvaluatorGenerator(alarmGroupObject, _alarmEnumGenerator);
		_deactivatorGenerator = new DeactivatorGenerator(alarmGroupObject, _alarmEnumGenerator);
		_valueProviderGenerator = new ValueProviderGenerator(alarmGroupObject, _alarmEnumGenerator);
		_inhibitOnlineChangeGenerator = new InhibitOnlineChangeGenerator(alarmGroupObject);
		_libraryIdentifiers = new NamespacePrefixedLibraryIdentifiers();
	}

	internal static string GetAlarmGroupFbInstanceName(string stAlarmGroupName)
	{
		return $"gen_Inst_{stAlarmGroupName}_AlarmGroup";
	}

	internal static string GetAlarmGroupFbName(string stAlarmGroupName, string stPrefixForDataSource)
	{
		return string.Format("{0}{1}{2}_AlarmGroup", stPrefixForDataSource, "__Alm_", stAlarmGroupName);
	}

	private string GetAlarmClassAssignment(IAlarm alarm, string stArrayToInitialize, int i, out AlarmClassObject alarmClass)
	{
		alarmClass = null;
		StringBuilder stringBuilder = new StringBuilder();
		try
		{
			alarmClass = alarm.GetAlarmClass(_alarmGroupObject.MetaObject.ProjectHandle) as AlarmClassObject;
			if (alarmClass == null)
			{
				stringBuilder.Append(_alarmGroupObject.MessageGuidPragma);
				stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarm, (AlarmProperty)5));
				stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(Strings.NoAlarmClassSelected_Error));
			}
		}
		catch (AlarmClassNotFoundException)
		{
			stringBuilder.Append(_alarmGroupObject.MessageGuidPragma);
			stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarm, (AlarmProperty)5));
			stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(Strings.AlarmClassNotFound_Error));
		}
		if (alarmClass != null)
		{
			stringBuilder.AppendLine("{implicit on}");
			stringBuilder.AppendFormat("{0}[{1}].SetAlarmClass({2}{3}.g_Inst.{4});", stArrayToInitialize, i, base.ApplicationPathForDataServer, AlarmConfigurationSTCodeGenerator.AlarmConfigurationGvlName, AlarmConfigurationSTCodeGenerator.GetAlarmClassInstanceName(alarmClass));
			stringBuilder.AppendLine("{implicit off}");
		}
		return stringBuilder.ToString();
	}

	private string GetMinPendingTimeAssignment(IAlarm alarm, int i)
	{
		StringBuilder stringBuilder = new StringBuilder();
		string minPendingTime = alarm.MinPendingTime;
		if (!string.IsNullOrEmpty(minPendingTime))
		{
			try
			{
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetConverterFromIEC().GetDuration(minPendingTime);
				stringBuilder.AppendFormat("gen_ArrAllAlarms[{0}].SetMinPendingTime({1});", i, minPendingTime);
			}
			catch (FormatException ex)
			{
				stringBuilder.Append(_alarmGroupObject.MessageGuidPragma);
				stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarm, (AlarmProperty)7));
				stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(ex.Message.Replace("'", string.Empty)));
			}
		}
		return stringBuilder.ToString();
	}

	private void SingleLatchVarDeclaration(int iAlarmIndex, int iLatchVarIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_LatchVariable{0}_{1} : {2};", iAlarmIndex, iLatchVarIndex, _libraryIdentifiers.ValueTypeBundle);
	}

	private void SingleLatchVarImplementation(int iAlarmIndex, int iLatchVarIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_apLatchVariables{0}[{1}] := ADR(m_LatchVariable{0}_{1});", iAlarmIndex, iLatchVarIndex);
	}

	private void LatchVarArrayDeclaration(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_apLatchVariables{0} : ARRAY [1..{1}] OF POINTER TO {2};", iAlarmIndex, iMaxArrayIndex, _libraryIdentifiers.ValueTypeBundle);
	}

	private void LatchVarArrayImplementation(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb)
	{
		sb.AppendFormat("\r\n\t            gen_ArrAllAlarmsAndEvents[{0}]^.m_paLatchVariables := ADR(m_apLatchVariables{0});\r\n\t            gen_ArrAllAlarmsAndEvents[{0}]^.m_usiCountLatchVariables := {1};", iAlarmIndex, iMaxArrayIndex);
	}

	private void ProcessLatchVariables(IAlarm alarm, int iAlarmIndex, StringBuilder sb, SingleLatchVarDelegate singleLatchVarDelegate, LatchVarArrayDelegate latchVarArrayDelegate)
	{
		int num = 0;
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val == null)
		{
			if (!string.IsNullOrEmpty(alarm.LatchVariable1))
			{
				num = 1;
				singleLatchVarDelegate(iAlarmIndex, num, sb);
			}
			if (!string.IsNullOrEmpty(alarm.LatchVariable2))
			{
				num = 2;
				singleLatchVarDelegate(iAlarmIndex, num, sb);
			}
		}
		else
		{
			int countLatchVariables = val.CountLatchVariables;
			bool flag = false;
			for (int num2 = countLatchVariables; num2 >= 1; num2--)
			{
				if (!string.IsNullOrEmpty(val.GetLatchVariable(num2)))
				{
					singleLatchVarDelegate(iAlarmIndex, num2, sb);
					if (!flag)
					{
						flag = true;
						num = num2;
					}
				}
			}
		}
		if (0 < num)
		{
			latchVarArrayDelegate(iAlarmIndex, num, sb);
		}
	}

	private void SingleMessageDeclaration(int iAlarmIndex, int iMessageIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_PlaceholderInfo{0}_{1} : {2};", iAlarmIndex, iMessageIndex, _libraryIdentifiers.PlaceholderInfo);
	}

	private void SingleMessageImplementation(int iAlarmIndex, int iMessageIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_apPlaceholderInfos{0}[{1}] := ADR(m_PlaceholderInfo{0}_{1});", iAlarmIndex, iMessageIndex);
	}

	private void MessageArrayDeclaration(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb)
	{
		sb.AppendFormat("m_apPlaceholderInfos{0} : ARRAY [1..{1}] OF POINTER TO {2};", iAlarmIndex, iMaxArrayIndex, _libraryIdentifiers.PlaceholderInfo);
	}

	private void MessageArrayImplementation(int iAlarmIndex, int iMaxArrayIndex, StringBuilder sb)
	{
		sb.AppendFormat("\r\n\t            gen_ArrAllAlarmsAndEvents[{0}]^.m_paPlaceholderInfo := ADR(m_apPlaceholderInfos{0});\r\n\t            gen_ArrAllAlarmsAndEvents[{0}]^.m_usiCountMessages := {1};", iAlarmIndex, iMaxArrayIndex);
	}

	private void ProcessMessages(IAlarm alarm, int iAlarmIndex, StringBuilder sb, SingleMessageDelegate singleMessageDelegate, MessageArrayDelegate messageArrayDelegate)
	{
		int num = 1;
		singleMessageDelegate(iAlarmIndex, num, sb);
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			int countMessages = val.CountMessages;
			bool flag = false;
			for (int num2 = countMessages; num2 >= 2; num2--)
			{
				if (!string.IsNullOrEmpty(val.GetMessageID(num2)))
				{
					singleMessageDelegate(iAlarmIndex, num2, sb);
					if (!flag)
					{
						flag = true;
						num = num2;
					}
				}
			}
		}
		messageArrayDelegate(iAlarmIndex, num, sb);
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
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", AlarmGroupFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(base.AttributeDataSourceIgnoreParent);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(FbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(FbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				Guid empty = Guid.Empty;
				xmlTextWriter.WriteAttributeString("id", ((!CompilerVersions.GE_V35_1) ? _alarmGroupObject.LanguageModelData.MethodIsDeactivatedGuid_LT_3_5_1_0 : _alarmGroupObject.LanguageModelData.MethodIsDeactivatedGuid_GE_3_5_1_0).ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "IsDeactivated");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodIsDeactivatedDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodIsDeactivatedImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetAlarmsGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetAlarms");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetAlarmsDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetAlarmsImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetEventsGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetEvents");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetEventsDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetEventsImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodSetActiveAlarmGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "SetActiveAlarm");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodSetActiveAlarmDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodSetActiveAlarmImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodSetActiveAlarmCountGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "SetActiveAlarmCount");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodSetActiveAlarmCountDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodSetActiveAlarmCountImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetValueProviderGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetValueProvider");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodGetValueProviderDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetValueProviderImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetTextListNameGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetTextListName");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetTextListNameDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetTextListNameImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodRaiseEventGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "RaiseEvent");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodRaiseEventDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodRaiseEventImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetNameGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetName");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetNameDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetNameImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetInternalIDGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetInternalID");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetInternalIDDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetInternalIDImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetStringIDGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetStringID");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetStringIDDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetStringIDImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (CompilerVersions.GE_V35_8)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetTextIDGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetTextID");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodGetTextIDDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetTextIDImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (CompilerVersions.GE_V35_10)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetStringID2Guid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetStringID2");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodGetStringID2Declaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetStringID2Implementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (CompilerVersions.GE_V35_6)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodFB_InitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "FB_Init");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodFbInitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodFbInitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (CompilerVersions.GE_V35_8)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodFB_ReinitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "FB_Reinit");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodFbReinitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodFbReinitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteRaw(_expressionEvaluatorGenerator.GenerateCode(codeTables));
				xmlTextWriter.WriteRaw(_changeEvaluatorGenerator.GenerateCode(codeTables));
				xmlTextWriter.WriteRaw(_deactivatorGenerator.GenerateCode(codeTables));
				xmlTextWriter.WriteRaw(_valueProviderGenerator.GenerateCode(codeTables));
			}
			bool flag = true;
			if (CompilerVersions.GE_V35_8)
			{
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				flag = alarms != null && alarms.Length != 0;
			}
			if (flag)
			{
				xmlTextWriter.WriteRaw(_alarmEnumGenerator.GenerateCode(codeTables));
			}
			if (CompilerVersions.GE_V35_8)
			{
				xmlTextWriter.WriteRaw(_inhibitOnlineChangeGenerator.GenerateCode(codeTables));
			}
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}
}
