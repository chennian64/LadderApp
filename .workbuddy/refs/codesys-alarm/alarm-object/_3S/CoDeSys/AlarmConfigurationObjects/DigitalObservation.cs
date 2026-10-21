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

[TypeGuid("{49B5B622-1E6E-4135-86F1-CBDAED25643C}")]
[StorageVersion("3.4.3.0")]
internal sealed class DigitalObservation : ExpressionObservation, IDigitalObservation, ISingleComparisonObservation, IExpressionObservation, IObservationType, IConfigurable, IExpressionObservation2, ISupportsRefactoringRenameOperation, ISupportsRefactoringRemoveOperation, ISupportsGenericRefactoringOperation, ISupportSimpleCsvExport, ISupportSimpleCsvImport, IHasExpression
{
	private const string EQUAL = "=";

	private const string NOT_EQUAL = "<>";

	[DefaultSerialization("Comparison")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Operator _comparison = (Operator)179;

	[DefaultSerialization("ExpressionToCompare")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stExpressionToCompare;

	public override string Name => Strings.DigitalObservation_Name;

	public override string Details => GetAlarmCondition(null, (EditorPosition)0);

	public override ObservationType Type => (ObservationType)0;

	public override IObservationType NewInstance => (IObservationType)(object)new DigitalObservation();

	public override Operator[] SupportedOperators => (Operator[])(object)new Operator[2]
	{
		(Operator)179,
		(Operator)180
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

	public override SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stExpression))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpression, (EditorPosition)102, tablePosition);
		}
		if (!string.IsNullOrEmpty(_stExpressionToCompare))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExpressionToCompare, (EditorPosition)104, tablePosition);
		}
		return list.ToArray();
	}

	public override string GetContentString(EditorPosition position)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between Unknown and I8
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Invalid comparison between Unknown and I8
		string result = string.Empty;
		if ((long)position != 102)
		{
			if ((long)position == 104)
			{
				result = _stExpressionToCompare;
			}
		}
		else
		{
			result = _stExpression;
		}
		return result;
	}

	public override IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Invalid comparison between Unknown and I8
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between Unknown and I8
		if ((long)position != 102)
		{
			if ((long)position == 104)
			{
				AlarmCommon.Replace(ref _stExpressionToCompare, nPositionOffset, nLength, stReplacement);
			}
		}
		else
		{
			AlarmCommon.Replace(ref _stExpression, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}

	protected override string GetAlarmCondition(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Expected I8, but got Unknown
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_0092: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Invalid comparison between Unknown and I4
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0050: Expected I8, but got Unknown
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Expected I8, but got Unknown
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a2: Invalid comparison between Unknown and I4
		CheckIncompleteConfiguration();
		string value = string.Empty;
		string value2 = string.Empty;
		if (!string.IsNullOrEmpty(stMessageGuidPragma))
		{
			long num = 0x66 | tablePosition;
			if (CompilerVersions.GE_V35_5)
			{
				value = Utils.GetErrorPositionPragma((EditorPosition)num);
				num = 0x68 | tablePosition;
				value2 = Utils.GetErrorPositionPragma((EditorPosition)num);
			}
			else
			{
				value = stMessageGuidPragma + Utils.GetErrorPositionPragma((EditorPosition)num);
				num = 0x68 | tablePosition;
				value2 = stMessageGuidPragma + Utils.GetErrorPositionPragma((EditorPosition)num);
			}
		}
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append(value).Append(_stExpression);
		if ((int)_comparison != 0)
		{
			stringBuilder.Append(" ");
			Operator comparison = _comparison;
			if ((int)comparison != 179)
			{
				if ((int)comparison == 180)
				{
					stringBuilder.Append("<>");
				}
			}
			else
			{
				stringBuilder.Append("=");
			}
			stringBuilder.Append(" ").Append(value2).Append(_stExpressionToCompare);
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

	public bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between Unknown and I8
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Invalid comparison between Unknown and I8
		bool result = false;
		EditorPosition val = (EditorPosition)(((IMessage)node).Position & 0xFF);
		if ((long)val != 102)
		{
			if ((long)val == 104)
			{
				_stExpressionToCompare = AlarmCommon.Replace(_stExpressionToCompare, renameOperation, node);
				result = true;
			}
		}
		else
		{
			_stExpression = AlarmCommon.Replace(_stExpression, renameOperation, node);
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
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between I8 and Unknown
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Invalid comparison between I8 and Unknown
		bool result = false;
		long position = ((IMessage)node).Position;
		EditorPosition val = (EditorPosition)(position & 0xFF);
		if (102 == (long)val)
		{
			if (!string.IsNullOrEmpty(_stExpression))
			{
				result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpression);
			}
		}
		else if (104 == (long)val && !string.IsNullOrEmpty(_stExpressionToCompare))
		{
			result = refactoringHelper3.PerformStandardOperationForTextSnippet(refactoringEvent, crossReferences, objectGuid, position, ref _stExpressionToCompare);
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
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, (179 == (int)_comparison) ? "=" : "<>", iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stExpressionToCompare, iAppendCounter);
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
		CheckRequiredColumnsAvailable(stCsvData, list, iRow, iColumn, 3);
		int num = 0;
		if (num < stCsvData.Length)
		{
			_stExpression = stCsvData[num];
			num++;
		}
		if (num < stCsvData.Length)
		{
			if ("=".Equals(stCsvData[num]))
			{
				_comparison = (Operator)179;
			}
			else if ("<>".Equals(stCsvData[num]))
			{
				_comparison = (Operator)180;
			}
			else
			{
				string arg = string.Format("{0}, {1}", "=", "<>");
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
		Utils.AddExpression(list, _stExpressionToCompare, EKindOfLiteral.Bool);
		return list;
	}

	private void CheckIncompleteConfiguration()
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(_stExpression))
		{
			throw new IncompleteConfigurationException((object)this, (EditorPosition)102);
		}
		if (string.IsNullOrEmpty(_stExpressionToCompare))
		{
			throw new IncompleteConfigurationException((object)this, (EditorPosition)104);
		}
	}
}
