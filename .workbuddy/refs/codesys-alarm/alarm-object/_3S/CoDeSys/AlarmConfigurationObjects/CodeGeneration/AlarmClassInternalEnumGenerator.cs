using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmClassInternalEnumGenerator : AbstractEnumGenerator
{
	private AlarmConfigurationObject _alarmConfigurationObject;

	private IAlarmClassObject[] _alarmClasses;

	internal string EnumName
	{
		get
		{
			string result = "Alm_AlarmConfiguration_Alarmclass_InternalIDs";
			if (base.CodegenerationForDataSource)
			{
				result = $"Alm_{base.FullyQualifiedApplicationName}_AlarmConfiguration_Alarmclass_InternalIDs";
			}
			return result;
		}
	}

	private string EnumDeclaration
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			if (base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit on}");
			}
			stringBuilder.AppendLine(string.Format("{0}{{attribute 'qualified_only'}}{3}\r\n{2}\r\nTYPE {1}:\r\n(", _alarmConfigurationObject.MessageGuidPragma, EnumName, GetEnumIdentifyingAttribute("57FD3019-C8EE-47A1-8E78-A63528DEB35F"), Utils.AttributeGeneratedIfNecessary));
			bool flag = false;
			if (_alarmClasses != null)
			{
				Dictionary<uint, object> dictionary = new Dictionary<uint, object>();
				for (int i = 0; i < _alarmClasses.Length; i++)
				{
					IAlarmClassObject obj = _alarmClasses[i];
					IAlarmClassObject2 val = (IAlarmClassObject2)(object)((obj is IAlarmClassObject2) ? obj : null);
					if (val != null && !dictionary.ContainsKey(val.InternalID))
					{
						dictionary.Add(val.InternalID, null);
						if (0 < i)
						{
							stringBuilder.Append(",");
						}
						stringBuilder.AppendLine($"{GetEnumMemberName(_alarmClasses[i])} := {val.InternalID}");
						flag = true;
					}
				}
			}
			if (!flag)
			{
				stringBuilder.AppendLine("ID_NoAlarmClasses");
			}
			stringBuilder.AppendLine("\r\n) UDINT;\r\nEND_TYPE");
			if (base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit off}");
			}
			return stringBuilder.ToString();
		}
	}

	internal AlarmClassInternalEnumGenerator(AlarmConfigurationObject alarmConfigurationObject, IAlarmClassObject[] alarmClasses, string stPrefix)
		: base((IObject)(object)alarmConfigurationObject, stPrefix)
	{
		_alarmConfigurationObject = alarmConfigurationObject;
		_alarmClasses = alarmClasses;
	}

	internal string GetEnumMemberName(IAlarmClassObject alarmClass)
	{
		return $"ID_{((IObject)alarmClass).MetaObject.Name}";
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("data-type");
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.AlarmclassInternalIDEnumGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", EnumName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(EnumDeclaration);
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
