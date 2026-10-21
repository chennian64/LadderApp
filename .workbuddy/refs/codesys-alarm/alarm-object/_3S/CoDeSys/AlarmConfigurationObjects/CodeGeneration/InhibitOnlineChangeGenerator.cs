using System.Collections.Generic;
using System.IO;
using System.Xml;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class InhibitOnlineChangeGenerator : OriginalDataSourceTypeGenerator
{
	private AlarmGroupObject _alarmGroupObject;

	internal string InhibitOnlineChangeFbName => string.Format("{0}{1}_InhibitOnlineChange", "__Alm_", _alarmGroupObject.MetaObject.Name);

	private string InhibitOnlineChangeFbDeclaration
	{
		get
		{
			byte b = (byte)Utils.GetCountLatchVariables(_alarmGroupObject.Alarms);
			return $"\r\n{{implicit on}}\r\n{base.OriginalDataSourceTypeAttribute}\r\n{_alarmGroupObject.MessageGuidPragma}FUNCTION_BLOCK {InhibitOnlineChangeFbName}\r\n{{implicit off}}\r\nVAR_INPUT\r\n\tm_byNumberOfLatchVariables : BYTE := {b};\r\nEND_VAR\r\n";
		}
	}

	internal InhibitOnlineChangeGenerator(AlarmGroupObject alarmGroupObject)
	{
		_alarmGroupObject = alarmGroupObject;
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("inhibit-online-change", XmlConvert.ToString(value: true));
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.InhibitOnlineChangeGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", InhibitOnlineChangeFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(InhibitOnlineChangeFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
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
}
