using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class DatabaseFileAlarmStorageSTCodeGenerator
{
	private const string METHOD_GET_SUBDIRECTORY = "GetSubDirectory";

	private const string METHOD_GET_FILELIMIT = "GetFileLimit";

	private const string METHOD_GET_MAX_RECORD_COUNT = "GetMaxRecordCount";

	private const ulong SQLITE_PAGE_SIZE = 32768uL;

	private const ulong SQLITE_MIN_FILE_SIZE = 196608uL;

	private const ulong SQLITE_COUNT_RECORDS_PER_PAGE = 364uL;

	private DatabaseFileAlarmStorageObject _databaseFileAlarmStorageObject;

	private Guid _gdApplicationObject;

	private string DatabaseFileAlarmStorageFbName => GetDatabaseFileAlarmStorageFbName(_databaseFileAlarmStorageObject.MetaObject.Name);

	private string DatabaseFileAlarmStorageFbDeclaration => string.Format("{{implicit on}}\r\n{0}FUNCTION_BLOCK {1} EXTENDS {2}DatabaseFileAlarmStorage\r\nVAR\r\n\tg_bDummy : BOOL := {2}GloballyForAlarmStorage.g_bDummy;\r\nEND_VAR\r\n{{implicit off}}", _databaseFileAlarmStorageObject.MessageGuidPragma, DatabaseFileAlarmStorageFbName, "AlarmManager.");

	private string DatabaseFileAlarmStorageFbImplementation => $"{_databaseFileAlarmStorageObject.MessageGuidPragma};\n";

	private string MethodGetSubdirectoryDeclaration => string.Format("{0}METHOD {1} : STRING\n", _databaseFileAlarmStorageObject.MessageGuidPragma, "GetSubDirectory");

	private string MethodGetSubdirectoryImplementation
	{
		get
		{
			string result = string.Empty;
			if (!string.IsNullOrEmpty(_databaseFileAlarmStorageObject.SubDirectory))
			{
				result = string.Format("{0} := '{1}';", "GetSubDirectory", _databaseFileAlarmStorageObject.Subdirectory);
			}
			return result;
		}
	}

	private string MethodGetFileLimitDeclaration => string.Format("{0}METHOD {1} : {2}FileLimit\n", _databaseFileAlarmStorageObject.MessageGuidPragma, "GetFileLimit", "AlarmManager.");

	private string MethodGetFileLimitImplementation
	{
		get
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0013: Invalid comparison between I4 and Unknown
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			FileLimit val = _databaseFileAlarmStorageObject.FileLimit.Type;
			if (2 == (int)val)
			{
				val = (FileLimit)1;
			}
			return string.Format("{0} := {1};", "GetFileLimit", ((object)(FileLimit)(ref val)).ToString());
		}
	}

	private string MethodGetMaxRecordCountDeclaration => string.Format("{0}METHOD {1} : UDINT\n", _databaseFileAlarmStorageObject.MessageGuidPragma, "GetMaxRecordCount");

	private string MethodGetMaxRecordCountImplementation
	{
		get
		{
			//IL_0026: Unknown result type (might be due to invalid IL or missing references)
			//IL_002b: Unknown result type (might be due to invalid IL or missing references)
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_002e: Invalid comparison between Unknown and I4
			//IL_0044: Unknown result type (might be due to invalid IL or missing references)
			//IL_0030: Unknown result type (might be due to invalid IL or missing references)
			//IL_0032: Invalid comparison between Unknown and I4
			//IL_008a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0090: Expected O, but got Unknown
			//IL_0097: Unknown result type (might be due to invalid IL or missing references)
			//IL_009c: Unknown result type (might be due to invalid IL or missing references)
			//IL_009f: Expected I8, but got Unknown
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.Append(_databaseFileAlarmStorageObject.MessageGuidPragma);
			ulong num = 0uL;
			FileLimit type = _databaseFileAlarmStorageObject.FileLimit.Type;
			if ((int)type != 1)
			{
				if ((int)type == 2)
				{
					IStorageSizeLimit val = (IStorageSizeLimit)_databaseFileAlarmStorageObject.FileLimit;
					ulong num2 = (ulong)(long)(val.Size * val.Unit);
					bool flag = true;
					if (196608 < num2)
					{
						flag = false;
						ulong num3 = (num2 - 196608) / 32768 * 32768 / 32768;
						if (0 < num3)
						{
							num = num3 * 364;
						}
						else
						{
							flag = true;
						}
					}
					if (flag)
					{
						stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)193));
						ulong num4 = 224uL;
						string stErrMsg = string.Format(Strings.MinFileSizeTooSmall_Error, num4);
						stringBuilder.AppendLine(Utils.GetCompileErrorPragma(stErrMsg));
						return stringBuilder.ToString();
					}
				}
			}
			else
			{
				num = ((ICountRecordsLimit)_databaseFileAlarmStorageObject.FileLimit).CountRecords;
				if (1 > num)
				{
					stringBuilder.AppendLine(Utils.GetErrorPositionPragma((EditorPosition)192));
					stringBuilder.AppendLine(Utils.GetCompileErrorPragma(Strings.MaxRowCountTooSmall_Error));
				}
			}
			stringBuilder.AppendLine(string.Format("{0} := {1};", "GetMaxRecordCount", num));
			return stringBuilder.ToString();
		}
	}

	internal DatabaseFileAlarmStorageSTCodeGenerator(DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject)
	{
		_databaseFileAlarmStorageObject = databaseFileAlarmStorageObject;
		int projectHandle = _databaseFileAlarmStorageObject.MetaObject.ProjectHandle;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(projectHandle, _databaseFileAlarmStorageObject.MetaObject.ObjectGuid, typeof(IApplicationObject));
		_gdApplicationObject = val.ObjectGuid;
	}

	internal static string GetDatabaseFileAlarmStorageFbName(string stAlarmStorageName)
	{
		return string.Format("{0}{1}_AlarmStorage", "__Alm_", stAlarmStorageName);
	}

	internal string GetLanguageModel(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("language-model");
			xmlTextWriter.WriteAttributeString("application-id", _gdApplicationObject.ToString());
			xmlTextWriter.WriteAttributeString("object-id", _databaseFileAlarmStorageObject.MetaObject.ObjectGuid.ToString());
			xmlTextWriter.WriteRaw(GenerateLanguageModel(codeTables));
			xmlTextWriter.WriteEndElement();
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}

	internal string GenerateLanguageModel(List<List<string>> codeTables)
	{
		new LocalUniqueIdGenerator();
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("inhibit-online-change", XmlConvert.ToString(value: true));
			xmlTextWriter.WriteAttributeString("id", _databaseFileAlarmStorageObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", DatabaseFileAlarmStorageFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(DatabaseFileAlarmStorageFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(DatabaseFileAlarmStorageFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _databaseFileAlarmStorageObject.LanguageModelData.MethodGetSubDirectoryGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _databaseFileAlarmStorageObject.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetSubDirectory");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetSubdirectoryDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetSubdirectoryImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
			if (_databaseFileAlarmStorageObject.FileLimit != null)
			{
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _databaseFileAlarmStorageObject.LanguageModelData.MethodGetFileLimitGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _databaseFileAlarmStorageObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetFileLimit");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodGetFileLimitDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetFileLimitImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
				xmlTextWriter.WriteStartElement("method");
				xmlTextWriter.WriteAttributeString("id", _databaseFileAlarmStorageObject.LanguageModelData.MethodGetMaxRecordCountGuid.ToString());
				xmlTextWriter.WriteAttributeString("pou-id", _databaseFileAlarmStorageObject.LanguageModelData.FbInstanceGuid.ToString());
				xmlTextWriter.WriteAttributeString("name", "GetMaxRecordCount");
				xmlTextWriter.WriteStartElement("interface");
				xmlTextWriter.WriteRaw(MethodGetMaxRecordCountDeclaration);
				xmlTextWriter.WriteEndElement();
				Utils.AddMethodImplementation(MethodGetMaxRecordCountImplementation, xmlTextWriter, codeTables);
				xmlTextWriter.WriteEndElement();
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
