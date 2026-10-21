using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmClassSTCodeGenerator : AbstractDataSourceLanguageModelProvider
{
	private const string METHOD_SET_ALARM_NOTIFIABLES = "SetAlarmNotifiables";

	private const string METHOD_SET_DISPLAY_OPTIONS = "SetDisplayOptions";

	private const string METHOD_FB_INIT = "FB_Init";

	private const string METHOD_FB_REINIT = "FB_Reinit";

	private AlarmClassObject _alarmClassObject;

	internal string AlarmClassFbName => string.Format("{0}{1}{2}_AlarmClass", base.PrefixForDataSource, "__Alm_", _alarmClassObject.MetaObject.Name);

	private string AlarmClassFbImplementation => $"{_alarmClassObject.MessageGuidPragma};\n";

	private string MethodSetAlarmNotifiablesDeclaration => string.Format("{0}METHOD {1}\n", _alarmClassObject.MessageGuidPragma, "SetAlarmNotifiables");

	private string MethodSetDisplayOptionsDeclaration => string.Format("{0}METHOD {1}\n", _alarmClassObject.MessageGuidPragma, "SetDisplayOptions");

	private string MethodFbInitDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tbInitRetains : BOOL;\r\n\tbInCopyCode : BOOL;\r\nEND_VAR", _alarmClassObject.MessageGuidPragma, "FB_Init");

	private string MethodFbInitImplementation
	{
		get
		{
			//IL_004d: Unknown result type (might be due to invalid IL or missing references)
			bool num = !base.CodegenerationForDataSource || CompilerVersions.LT_V35_1;
			string text = string.Empty;
			if (num)
			{
				text = $"\t\tSetArchiving({_alarmClassObject.Archiving});";
			}
			string text2 = string.Empty;
			if (num)
			{
				text2 = string.Format("\tSetAcknowledgeMethod({0}AcknowledgeMethod.{1});\r\n\tSetAcknowledgeSeparately({2});\r\n", "AlarmManager.", _alarmClassObject.AcknowledgeMethod, _alarmClassObject.AcknowledgeSeparately);
			}
			string text3 = string.Empty;
			if (num)
			{
				text3 = "\t\tSetAlarmNotifiables();";
			}
			return $"\t\tSetPriority({_alarmClassObject.Priority});\t\r\n{text}\r\n{text2}\r\n\tSetName('{_alarmClassObject.MetaObject.Name}');\r\n{text3}\r\n\tSetDisplayOptions();\r\n\tSetInternalID({_alarmClassObject.InternalID});";
		}
	}

	private string MethodFbReinitDeclaration => string.Format("{0}METHOD {1} : BOOL", _alarmClassObject.MessageGuidPragma, "FB_Reinit");

	private string MethodFbReinitImplementation => "FB_Init(FALSE, FALSE);";

	internal AlarmClassSTCodeGenerator(AlarmClassObject alarmClassObject, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
		: base(stPrefix, stAppPath, (IObject)(object)alarmClassObject, dutMembers)
	{
		_alarmClassObject = alarmClassObject;
	}

	private void AppendDataSourceIgnoreAttribute(StringBuilder sb)
	{
		if (CompilerVersions.GE_V35_1)
		{
			sb.AppendLine("{attribute 'DataSourceIgnore'}");
		}
	}

	private string GetAlarmClassFbDeclaration(LocalUniqueIdGenerator notificationActionIdGenerator, out IAlarmNotifableSTCodeGenerator[] alarmNotifableSTCodeGenerators)
	{
		//IL_0109: Unknown result type (might be due to invalid IL or missing references)
		//IL_0111: Unknown result type (might be due to invalid IL or missing references)
		//IL_012b: Unknown result type (might be due to invalid IL or missing references)
		alarmNotifableSTCodeGenerators = null;
		string text = string.Empty;
		StringBuilder stringBuilder = null;
		IAlarmNotificationAction[] notificationActions = _alarmClassObject.NotificationActions;
		if (notificationActions != null)
		{
			List<IAlarmNotifableSTCodeGenerator> list = new List<IAlarmNotifableSTCodeGenerator>();
			for (int i = 0; i < notificationActions.Length; i++)
			{
				string stUniqueID = notificationActionIdGenerator.GetNext(bMarkAsUsed: true).ToString();
				IAlarmNotifableSTCodeGenerator alarmNotifableSTCodeGenerator = AlarmNotifableSTCodeGeneratorFactory.Instance.GetAlarmNotifableSTCodeGenerator(notificationActions[i], i, _alarmClassObject.MessageGuidPragma, stUniqueID, _alarmClassObject.MetaObject.Name);
				if (alarmNotifableSTCodeGenerator != null)
				{
					list.Add(alarmNotifableSTCodeGenerator);
				}
			}
			if (0 < list.Count)
			{
				alarmNotifableSTCodeGenerators = list.ToArray();
				stringBuilder = new StringBuilder();
				for (int j = 0; j < alarmNotifableSTCodeGenerators.Length; j++)
				{
					stringBuilder.AppendFormat("\t{0} : {1};\r\n", alarmNotifableSTCodeGenerators[j].GetInstanceName(j), alarmNotifableSTCodeGenerators[j].FbName);
				}
				AppendDataSourceIgnoreAttribute(stringBuilder);
				stringBuilder.AppendFormat("\tgen_Notifiables : ARRAY[0..{0}] OF {1}IAlarmNotifiable;\r\n", alarmNotifableSTCodeGenerators.Length - 1, "AlarmManager.");
				text = stringBuilder.ToString();
			}
		}
		stringBuilder = new StringBuilder();
		for (int k = 2; k <= 4; k++)
		{
			AlarmState val = (AlarmState)k;
			IDisplayOptions displayOptions = _alarmClassObject.GetDisplayOptions(val);
			if (displayOptions != null)
			{
				AppendDataSourceIgnoreAttribute(stringBuilder);
				stringBuilder.AppendFormat("\tgen_DisplayOptions{0} : {1}DisplayOptions;\r\n", val, "AlarmManager.");
			}
		}
		AppendDataSourceIgnoreAttribute(stringBuilder);
		stringBuilder.AppendFormat("\tgen_DisplayOptions : ARRAY[{0}..{1}] OF POINTER TO {2}DisplayOptions;\r\n", 2, 4, "AlarmManager.");
		string text2 = stringBuilder.ToString();
		return string.Format("{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} EXTENDS {3}AlarmClass\r\nVAR\r\n{4}\r\n{5}\r\nEND_VAR\r\n{{implicit off}}\r\n", base.AttributeDataSourceLanguageModelProvider, _alarmClassObject.MessageGuidPragma, AlarmClassFbName, "AlarmManager.", text, text2);
	}

	private string GetMethodSetAlarmNotifiablesImplementation(IAlarmNotifableSTCodeGenerator[] alarmNotifableSTCodeGenerators)
	{
		string result = string.Empty;
		if (alarmNotifableSTCodeGenerators != null)
		{
			int num = alarmNotifableSTCodeGenerators.Length;
			StringBuilder stringBuilder = new StringBuilder();
			for (int i = 0; i < num; i++)
			{
				stringBuilder.AppendFormat("gen_Notifiables[{0}] := {1};\r\n", i, alarmNotifableSTCodeGenerators[i].GetInstanceName(i));
			}
			string arg = stringBuilder.ToString();
			result = $"{arg}\r\nm_paitfAlarmNotifiables := ADR(gen_Notifiables);\r\nm_iCountNotifiables := {num};\r\n";
		}
		return result;
	}

	private string GetMethodSetDisplayOptionsImplementation()
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0106: Unknown result type (might be due to invalid IL or missing references)
		//IL_0110: Expected I4, but got Unknown
		//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c7: Expected I4, but got Unknown
		//IL_01be: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d8: Unknown result type (might be due to invalid IL or missing references)
		StringBuilder stringBuilder = new StringBuilder();
		for (int i = 2; i <= 4; i++)
		{
			AlarmState val = (AlarmState)i;
			IDisplayOptions displayOptions = _alarmClassObject.GetDisplayOptions(val);
			if (displayOptions == null)
			{
				continue;
			}
			string text = $"gen_DisplayOptions{val}";
			stringBuilder.AppendFormat("\tgen_DisplayOptions[{0}] := ADR({1});\r\n", i, text);
			if (!string.IsNullOrEmpty(displayOptions.FontName))
			{
				if (CompilerVersions.GE_V35_10)
				{
					int num = ((displayOptions.FontColor.ToArgb() != 0) ? displayOptions.FontColor.ToArgb() : Color.Black.ToArgb());
					stringBuilder.AppendFormat("\t{0}.Font.sName := '{1}';\r\n\t{0}.Font.iHeight := {2};\r\n\t{0}.Font.dwFlags := {3};\r\n\t{0}.Font.dwColor := {4};\r\n", text, displayOptions.FontName, (int)displayOptions.FontSize, (int)displayOptions.Style, (uint)num);
				}
				else
				{
					stringBuilder.AppendFormat("\t{0}.Font.sName := '{1}';\r\n\t{0}.Font.iHeight := {2};\r\n\t{0}.Font.dwFlags := {3};\r\n\t{0}.Font.dwColor := {4};\r\n", text, displayOptions.FontName, (int)displayOptions.FontSize, (int)displayOptions.Style, (uint)displayOptions.FontColor.ToArgb());
				}
			}
			if (displayOptions.BackgroundColor != null)
			{
				stringBuilder.AppendFormat("\t{0}.dwBackgroundColor := {1};\r\n", text, (uint)displayOptions.BackgroundColor.Color.ToArgb());
			}
			if (string.IsNullOrEmpty(displayOptions.BitmapID))
			{
				continue;
			}
			stringBuilder.AppendFormat("\t{0}.sBitmapID := '{1}';\r\n\t{0}.xTransparent := {2};\r\n", text, displayOptions.BitmapID, displayOptions.Transparent);
			if (!displayOptions.Transparent)
			{
				continue;
			}
			if (displayOptions.TransparentColor == null)
			{
				int num2 = APEnvironment.DisplayOptionsTableColumns.GetColumnIndex((DisplayOptionsProperty)6);
				if (0 > num2)
				{
					num2 = 0;
				}
				EditorPosition editorPosition = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)2, i, (byte)num2);
				stringBuilder.Append(_alarmClassObject.MessageGuidPragma);
				stringBuilder.AppendLine(Utils.GetErrorPositionPragma(editorPosition));
				stringBuilder.AppendLine(Utils.GetPrecompileErrorPragma(Strings.NoTransparentColor_Error));
			}
			else
			{
				stringBuilder.AppendFormat("\t{0}.dwTransparentColor := {1};\r\n", text, (uint)displayOptions.TransparentColor.Color.ToArgb());
			}
		}
		stringBuilder.AppendLine("\tm_papDisplayOptions := ADR(gen_DisplayOptions);");
		return stringBuilder.ToString();
	}

	protected override string GenerateLanguageModel(List<List<string>> codeTables)
	{
		LocalUniqueIdGenerator notificationActionIdGenerator = new LocalUniqueIdGenerator();
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			IAlarmNotifableSTCodeGenerator[] alarmNotifableSTCodeGenerators = null;
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("id", _alarmClassObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", AlarmClassFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(base.AttributeDataSourceIgnoreParent);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(GetAlarmClassFbDeclaration(notificationActionIdGenerator, out alarmNotifableSTCodeGenerators));
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(AlarmClassFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmClassObject.LanguageModelData.MethodFB_InitGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmClassObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "FB_Init");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodFbInitDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodFbInitImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (CompilerVersions.GE_V35_6)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmClassObject.LanguageModelData.MethodFB_ReinitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmClassObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "FB_Reinit");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodFbReinitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodFbReinitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			if (!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _alarmClassObject.LanguageModelData.MethodSetAlarmNotifiablesGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _alarmClassObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "SetAlarmNotifiables");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodSetAlarmNotifiablesDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(GetMethodSetAlarmNotifiablesImplementation(alarmNotifableSTCodeGenerators), xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmClassObject.LanguageModelData.MethodSetDisplayOptionsGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmClassObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "SetDisplayOptions");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodSetDisplayOptionsDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(GetMethodSetDisplayOptionsImplementation(), xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if ((!base.CodegenerationForDataSource || CompilerVersions.LT_V35_1) && alarmNotifableSTCodeGenerators != null)
			{
				for (int i = 0; i < alarmNotifableSTCodeGenerators.Length; i++)
				{
					xmlTextWriter.WriteRaw(alarmNotifableSTCodeGenerators[i].GenerateCode(codeTables));
				}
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
