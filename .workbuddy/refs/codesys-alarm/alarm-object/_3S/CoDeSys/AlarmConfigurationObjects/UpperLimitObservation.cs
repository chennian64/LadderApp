using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{C80CF0D0-E3F9-4971-85B2-8D06284AAC37}")]
[StorageVersion("3.4.3.0")]
internal sealed class UpperLimitObservation : HysteresisSupportingObservation, IUpperLimitObservation, ISingleComparisonObservation, IExpressionObservation, IObservationType, IConfigurable, IHysteresisSupportingObservation, IExpressionObservation2, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, ISupportSimpleCsvExport, ISupportSimpleCsvImport, IHasExpression
{
	private const string GREATER = ">";

	private const string GREATER_EQUAL = ">=";

	[DefaultSerialization("Comparison")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Operator _comparison = (Operator)176;

	[DefaultSerialization("ExpressionToCompare")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stExpressionToCompare;

	public override string Name => Strings.UpperLimitObservation_Name;

	public override string Details => GetAlarmCondition(null, (EditorPosition)0);

	public override ObservationType Type => (ObservationType)1;

	public override IObservationType NewInstance => (IObservationType)(object)new UpperLimitObservation();

	public override Operator[] SupportedOperators => (Operator[])(object)new Operator[2]
	{
		(Operator)176,
		(Operator)178
	};

	public Operator Comparison
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _comparison;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			CheckSupportedOperator(value);
			_comparison = value;
		}
	}

	public string ExpressionToCompare
	{
		get
		{
			return _stExpressionToCompare;
		}
		set
		{
			_stExpressionToCompare = value;
		}
	}

	private string ComparisonOperator
	{
		get
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_000d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0013: Invalid comparison between Unknown and I4
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			//IL_001b: Invalid comparison between Unknown and I4
			string result = string.Empty;
			Operator comparison = _comparison;
			if ((int)comparison != 176)
			{
				if ((int)comparison == 178)
				{
					result = ">=";
				}
			}
			else
			{
				result = ">";
			}
			return result;
		}
	}

	public override SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stExpression))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpression, (EditorPosition)105, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stExpressionToCompare))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpressionToCompare, (EditorPosition)107, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stHysteresis))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stHysteresis, (EditorPosition)108, tablePosition);
		}
		return list.ToArray();
	}

	public override string GetContentString(EditorPosition position)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Invalid comparison between Unknown and I8
		string result = string.Empty;
		_003F val = position - 105;
		if ((long)val <= 3L)
		{
			switch ((uint)val)
			{
			case 0u:
				result = _stExpression;
				break;
			case 2u:
				result = _stExpressionToCompare;
				break;
			case 3u:
				result = _stHysteresis;
				break;
			}
		}
		return result;
	}

	public override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between Unknown and I8
		_003F val = position - 105;
		if ((long)val <= 3L)
		{
			switch ((uint)val)
			{
			case 0u:
				AlarmCommon.Replace(ref _stExpression, nPositionOffset, nLength, stReplacement);
				break;
			case 2u:
				_stExpressionToCompare = _stExpressionToCompare.Remove(nPositionOffset, nLength);
				_stExpressionToCompare = _stExpressionToCompare.Insert(nPositionOffset, stReplacement);
				break;
			case 3u:
				AlarmCommon.Replace(ref _stHysteresis, nPositionOffset, nLength, stReplacement);
				break;
			}
		}
		return null;
	}

	protected override string GetAlarmCondition(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		CheckIncompleteConfiguration();
		string expressionPragma = GetExpressionPragma(stMessageGuidPragma, tablePosition);
		string expressionToComparePragma = GetExpressionToComparePragma(stMessageGuidPragma, tablePosition);
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append(expressionPragma).Append(_stExpression);
		if ((int)_comparison != 0)
		{
			stringBuilder.Append(" ");
			stringBuilder.Append(ComparisonOperator);
			stringBuilder.Append(" ").Append(expressionToComparePragma).Append(_stExpressionToCompare);
		}
		return stringBuilder.ToString();
	}

	public override string GetLanguageModelContribution(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		return GetAlarmCondition(stMessageGuidPragma, tablePosition);
	}

	public bool DeriveExpression(string stExpression)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		IOperatorExpression operatorExpression = null;
		bool num = CheckOperatorExpression(stExpression, out operatorExpression);
		if (num)
		{
			_comparison = operatorExpression.Code;
			_stExpression = ((IExprement)operatorExpression.Operands[0]).ToString();
			_stExpressionToCompare = ((IExprement)operatorExpression.Operands[1]).ToString();
		}
		return num;
	}

	public override string GetHysteresisConsideringExpression(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		CheckIncompleteConfiguration();
		if (string.IsNullOrEmpty(_stHysteresis))
		{
			return null;
		}
		string expressionPragma = GetExpressionPragma(stMessageGuidPragma, tablePosition);
		string expressionToComparePragma = GetExpressionToComparePragma(stMessageGuidPragma, tablePosition);
		string hysteresisExpressionPragma = GetHysteresisExpressionPragma(stMessageGuidPragma, tablePosition);
		return GetUpperLimitHysteresisExpression(expressionPragma, ComparisonOperator, hysteresisExpressionPragma, expressionToComparePragma, _stExpressionToCompare);
	}

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I8
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		_003F val2 = val - 105;
		if ((long)val2 <= 3L)
		{
			switch ((uint)val2)
			{
			case 0u:
				_stExpression = AlarmCommon.Replace(_stExpression, renameOperation, node);
				result = true;
				break;
			case 2u:
				_stExpressionToCompare = AlarmCommon.Replace(_stExpressionToCompare, renameOperation, node);
				result = true;
				break;
			case 3u:
				_stHysteresis = AlarmCommon.Replace(_stHysteresis, renameOperation, node);
				result = true;
				break;
			}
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
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Invalid comparison between Unknown and I8
		bool result = false;
		long position = ((IMessage)node).Position;
		EditorPosition val = (EditorPosition)(position & 0xFF);
		_003F val2 = val - 105;
		if ((long)val2 <= 3L)
		{
			switch ((uint)val2)
			{
			case 0u:
				if (!string.IsNullOrEmpty(_stExpression))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpression);
				}
				break;
			case 2u:
				if (!string.IsNullOrEmpty(_stExpressionToCompare))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpressionToCompare);
				}
				break;
			case 3u:
				if (!string.IsNullOrEmpty(_stHysteresis))
				{
					result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stHysteresis);
				}
				break;
			}
		}
		return result;
	}

	public string GetCsvSnippet(string stDelimiter, int iCountColumns)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Invalid comparison between I4 and Unknown
		StringBuilder stringBuilder = new StringBuilder();
		int iAppendCounter = 0;
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stExpression, iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, (176 == (int)_comparison) ? ">" : ">=", iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stExpressionToCompare, iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stHysteresis, iAppendCounter);
		for (int i = iAppendCounter; i < iCountColumns; i++)
		{
			stringBuilder.Append(stDelimiter);
		}
		return stringBuilder.ToString();
	}

	public ICollection<IMessage> FillFromCsv(string[] stCsvData, int iRow, int iColumn)
	{
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		List<IMessage> list = new List<IMessage>();
		CheckRequiredColumnsAvailable(stCsvData, list, iRow, iColumn, 4);
		int num = 0;
		if (num < stCsvData.Length)
		{
			_stExpression = stCsvData[num];
			num++;
		}
		if (num < stCsvData.Length)
		{
			if (">".Equals(stCsvData[num]))
			{
				_comparison = (Operator)176;
			}
			else if (">=".Equals(stCsvData[num]))
			{
				_comparison = (Operator)178;
			}
			else
			{
				string arg = string.Format("{0}, {1}", ">", ">=");
				string stMessage = string.Format(Strings.ImportUnknownComparisonOperator_Error, stCsvData[num], arg);
				list.Add((IMessage)(object)new AlarmImportMessage(stMessage, (Severity)2, iRow, iColumn, num));
			}
			num++;
		}
		if (num < stCsvData.Length)
		{
			_stExpressionToCompare = stCsvData[num];
			num++;
		}
		if (num < stCsvData.Length)
		{
			_stHysteresis = stCsvData[num];
			num++;
		}
		CheckForUnusedDetailColumns(stCsvData, list, iRow, iColumn, num);
		if (list.Count == 0)
		{
			return null;
		}
		return list;
	}

	public override ICollection<string> DetermineExpressions()
	{
		List<string> list = new List<string>();
		list.AddRange(base.DetermineExpressions());
		Utils.AddExpression(list, _stExpressionToCompare, EKindOfLiteral.Numeric);
		return list;
	}

	private string GetExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = 0x69 | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	private string GetExpressionToComparePragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = 0x6B | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	private string GetHysteresisExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = 0x6C | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	private void CheckIncompleteConfiguration()
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(_stExpression))
		{
			throw new IncompleteConfigurationException((object)this, (EditorPosition)105);
		}
		if (string.IsNullOrEmpty(_stExpressionToCompare))
		{
			throw new IncompleteConfigurationException((object)this, (EditorPosition)107);
		}
	}
}
