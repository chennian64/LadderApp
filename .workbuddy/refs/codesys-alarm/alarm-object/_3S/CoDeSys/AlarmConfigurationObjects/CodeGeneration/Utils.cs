using System.Collections.Generic;
using System.Xml;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal static class Utils
{
	private static IEditorPositionCalculator2 s_editorPositionCalculator;

	internal static IEditorPositionCalculator2 EditorPositionCalculator
	{
		get
		{
			if (s_editorPositionCalculator == null)
			{
				s_editorPositionCalculator = (IEditorPositionCalculator2)(object)new EditorPositionCalculator();
			}
			return s_editorPositionCalculator;
		}
	}

	internal static string AttributeNoPrecompileChecks
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_8)
			{
				result = $"{{attribute '{CompileAttributes.ATTRIBUTE_NO_PRECOMPILE_CHECKS}'}}";
			}
			return result;
		}
	}

	internal static string AttributeGeneratedIfNecessary
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_8_30)
			{
				result = $"{{attribute '{CompileAttributes.ATTRIBUTE_SIGNATURE_FLAG}' := '{256L}'}} {{attribute '{CompileAttributes.ATTRIBUTE_POU_FLAG}' := '{32L}'}}";
			}
			return result;
		}
	}

	internal static string GetPrecompileErrorPragma(string stErrMsg)
	{
		return $"{{error '{stErrMsg}'}}\n";
	}

	internal static string GetCompileErrorPragma(string stErrMsg)
	{
		return $"{{error '{stErrMsg}' show_compile}}\n";
	}

	internal static string GetCompileWarningPragma(string stErrMsg)
	{
		return $"{{warning '{stErrMsg}' show_compile}}\n";
	}

	internal static string GetErrorPositionPragma(EditorPosition editorPosition)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Expected I8, but got Unknown
		return $"\t{{p {(long)editorPosition}}}";
	}

	internal static string GetErrorPositionPragma(string stMessageGuidPragma, long lEditorPosition)
	{
		if (CompilerVersions.GE_V35_5)
		{
			return GetErrorPositionPragma((EditorPosition)lEditorPosition);
		}
		return stMessageGuidPragma + GetErrorPositionPragma((EditorPosition)lEditorPosition);
	}

	internal static string GetErrorPositionPragma(IAlarm alarm, AlarmProperty column)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		int num = APEnvironment.AlarmTableColumns.GetColumnIndex(column);
		if (0 > num)
		{
			num = 0;
		}
		return GetErrorPositionPragma(((IEditorPositionCalculator)EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, alarm.ID.GetHashCode(), (byte)num));
	}

	internal static void AddMethodImplementation(string stImplementation, XmlTextWriter xmlwriter, List<List<string>> codeTables)
	{
		xmlwriter.WriteStartElement("body");
		if (codeTables == null)
		{
			xmlwriter.WriteRaw(stImplementation);
		}
		else
		{
			xmlwriter.WriteAttributeString("string-table-reference", codeTables.Count.ToString());
			List<string> list = new List<string>();
			list.Add(stImplementation);
			codeTables.Add(list);
		}
		xmlwriter.WriteEndElement();
	}

	internal static int GetCountLatchVariables(IAlarm[] alarms)
	{
		int result = 2;
		if (alarms != null && alarms.Length != 0)
		{
			IAlarm obj = alarms[0];
			IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
			if (val != null)
			{
				result = val.CountLatchVariables;
			}
		}
		return result;
	}

	internal static void AddExpression(List<string> lstExpressions, string stExpression, EKindOfLiteral eWhichKindOfLiteralPossible)
	{
		if (string.IsNullOrEmpty(stExpression))
		{
			return;
		}
		if (CompilerVersions.GE_V35_10_10)
		{
			bool flag = false;
			if (eWhichKindOfLiteralPossible == EKindOfLiteral.Bool)
			{
				bool result = false;
				flag = bool.TryParse(stExpression, out result);
			}
			else if (EKindOfLiteral.Numeric == eWhichKindOfLiteralPossible)
			{
				long result2 = 0L;
				flag = long.TryParse(stExpression, out result2);
			}
			if (!flag)
			{
				lstExpressions.Add(stExpression);
			}
		}
		else
		{
			lstExpressions.Add(stExpression);
		}
	}
}
