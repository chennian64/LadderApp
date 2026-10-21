using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AreaObservation : HysteresisSupportingObservation, IExpressionObservation2, IExpressionObservation, IObservationType, IConfigurable, ISupportSimpleCsvExport, ISupportSimpleCsvImport, IHasExpression
{
	private const string LESS = "<";

	private const string LESS_EQUAL = "<=";

	[DefaultSerialization("ComparisonLowerBound")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(/*Could not decode attribute arguments.*/)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Operator _comparisonLowerBound = (Operator)175;

	[DefaultSerialization("LowerBound")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stLowerBound;

	[DefaultSerialization("ComparisonUpperBound")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(/*Could not decode attribute arguments.*/)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Operator _comparisonUpperBound = (Operator)175;

	[DefaultSerialization("UpperBound")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stUpperBound;

	public override string Details => GetAlarmCondition(null, (EditorPosition)0);

	public override Operator[] SupportedOperators => (Operator[])(object)new Operator[2]
	{
		(Operator)175,
		(Operator)177
	};

	public Operator ComparisonLowerBound
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _comparisonLowerBound;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			CheckSupportedOperator(value);
			_comparisonLowerBound = value;
		}
	}

	public string LowerBound
	{
		get
		{
			return _stLowerBound;
		}
		set
		{
			_stLowerBound = value;
		}
	}

	public Operator ComparisonUpperBound
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _comparisonUpperBound;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			CheckSupportedOperator(value);
			_comparisonUpperBound = value;
		}
	}

	public string UpperBound
	{
		get
		{
			return _stUpperBound;
		}
		set
		{
			_stUpperBound = value;
		}
	}

	protected abstract EditorPosition ExpressionPosition { get; }

	protected abstract EditorPosition LowerBoundExpressionPosition { get; }

	protected abstract EditorPosition UpperBoundExpressionPosition { get; }

	protected abstract EditorPosition HysteresisExpressionPosition { get; }

	protected override string GetAlarmCondition(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		CheckIncompleteConfiguration();
		string expressionPragma = GetExpressionPragma(stMessageGuidPragma, tablePosition);
		string lowerBoundExpressionPragma = GetLowerBoundExpressionPragma(stMessageGuidPragma, tablePosition);
		string upperBoundExpressionPragma = GetUpperBoundExpressionPragma(stMessageGuidPragma, tablePosition);
		StringBuilder stringBuilder = new StringBuilder();
		if (!string.IsNullOrEmpty(_stLowerBound))
		{
			AppendLowerBound(stringBuilder, lowerBoundExpressionPragma, expressionPragma);
		}
		if (!string.IsNullOrEmpty(_stLowerBound) && !string.IsNullOrEmpty(_stUpperBound))
		{
			stringBuilder.Append(" AND");
		}
		if (!string.IsNullOrEmpty(_stUpperBound))
		{
			AppendUpperBound(stringBuilder, expressionPragma, upperBoundExpressionPragma);
		}
		return stringBuilder.ToString();
	}

	public bool DeriveExpression(string stExpression)
	{
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Invalid comparison between I4 and Unknown
		//IL_00ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00db: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stExpression, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IExpression val2 = ((IParser2)((obj is IParser2) ? obj : null)).ParseExpression();
		bool flag = val2 != null;
		IOperatorExpression val3 = null;
		if (flag)
		{
			val3 = (IOperatorExpression)(object)((val2 is IOperatorExpression) ? val2 : null);
			flag = val3 != null;
		}
		if (flag)
		{
			flag = 127 == (int)val3.Code;
		}
		IOperatorExpression val4 = null;
		IOperatorExpression val5 = null;
		if (flag)
		{
			IExpression obj2 = val3.Operands[0];
			val4 = (IOperatorExpression)(object)((obj2 is IOperatorExpression) ? obj2 : null);
			IExpression obj3 = val3.Operands[1];
			val5 = (IOperatorExpression)(object)((obj3 is IOperatorExpression) ? obj3 : null);
			flag = val4 != null && val5 != null;
		}
		if (flag)
		{
			try
			{
				CheckSupportedOperator(val4.Code);
				CheckSupportedOperator(val5.Code);
			}
			catch (ArgumentException)
			{
				flag = false;
			}
		}
		if (flag)
		{
			flag = ((IExprement)val4.Operands[1]).ToString().Equals(((IExprement)val5.Operands[0]).ToString(), StringComparison.OrdinalIgnoreCase);
		}
		if (flag)
		{
			_comparisonLowerBound = val4.Code;
			_comparisonUpperBound = val5.Code;
			_stExpression = ((IExprement)val4.Operands[1]).ToString();
			_stLowerBound = ((IExprement)val4.Operands[0]).ToString();
			_stUpperBound = ((IExprement)val5.Operands[1]).ToString();
		}
		return flag;
	}

	public string GetCsvSnippet(string stDelimiter, int iCountColumns)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Invalid comparison between I4 and Unknown
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Invalid comparison between I4 and Unknown
		StringBuilder stringBuilder = new StringBuilder();
		int iAppendCounter = 0;
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stExpression, iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, (175 == (int)_comparisonLowerBound) ? "<" : "<=", iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stLowerBound, iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, (175 == (int)_comparisonUpperBound) ? "<" : "<=", iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stUpperBound, iAppendCounter, stDelimiter);
		iAppendCounter = AlarmCommon.AppendToStringBuilder(stringBuilder, _stHysteresis, iAppendCounter);
		for (int i = iAppendCounter; i < iCountColumns; i++)
		{
			stringBuilder.Append(stDelimiter);
		}
		return stringBuilder.ToString();
	}

	public ICollection<IMessage> FillFromCsv(string[] stCsvData, int iRow, int iColumn)
	{
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		List<IMessage> list = new List<IMessage>();
		CheckRequiredColumnsAvailable(stCsvData, list, iRow, iColumn, 6);
		int num = 0;
		if (num < stCsvData.Length)
		{
			_stExpression = stCsvData[num];
			num++;
		}
		if (num < stCsvData.Length)
		{
			_comparisonLowerBound = DetermineComparisonOperator(stCsvData[num], list, iRow, iColumn + num);
			num++;
		}
		if (num < stCsvData.Length)
		{
			_stLowerBound = stCsvData[num];
			num++;
		}
		if (num < stCsvData.Length)
		{
			_comparisonUpperBound = DetermineComparisonOperator(stCsvData[num], list, iRow, iColumn + num);
			num++;
		}
		if (num < stCsvData.Length)
		{
			_stUpperBound = stCsvData[num];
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
		Utils.AddExpression(list, _stLowerBound, EKindOfLiteral.Numeric);
		Utils.AddExpression(list, _stUpperBound, EKindOfLiteral.Numeric);
		return list;
	}

	private void AppendLowerBound(StringBuilder sb, string stExpressionPragma, string stLowerBoundExpressionPragma)
	{
		if (!string.IsNullOrEmpty(_stLowerBound))
		{
			sb.Append(stExpressionPragma).Append(_stLowerBound).Append(" ");
			sb.Append(GetLowerBoundComparisonOperator(bInverse: false));
			sb.Append(stLowerBoundExpressionPragma).Append(_stExpression);
		}
	}

	private void AppendUpperBound(StringBuilder sb, string stExpressionPragma, string stUpperBoundExpressionPragma)
	{
		if (!string.IsNullOrEmpty(_stUpperBound))
		{
			if (0 < sb.Length)
			{
				sb.Append(" ");
			}
			sb.Append(stExpressionPragma).Append(_stExpression).Append(" ");
			sb.Append(GetUpperBoundComparisonOperator(bInverse: false));
			sb.Append(stUpperBoundExpressionPragma).Append(_stUpperBound);
		}
	}

	protected string GetExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = ExpressionPosition | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	protected string GetLowerBoundExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = LowerBoundExpressionPosition | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	protected string GetUpperBoundExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = UpperBoundExpressionPosition | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	protected string GetHysteresisExpressionPragma(string stMessageGuidPragma, EditorPosition tablePosition)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected I8, but got Unknown
		if (string.IsNullOrEmpty(stMessageGuidPragma))
		{
			return string.Empty;
		}
		long lEditorPosition = HysteresisExpressionPosition | tablePosition;
		return Utils.GetErrorPositionPragma(stMessageGuidPragma, lEditorPosition);
	}

	protected void CheckIncompleteConfiguration()
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(_stExpression))
		{
			throw new IncompleteConfigurationException((object)this, ExpressionPosition);
		}
		if (string.IsNullOrEmpty(_stLowerBound))
		{
			throw new IncompleteConfigurationException((object)this, LowerBoundExpressionPosition);
		}
		if (string.IsNullOrEmpty(_stUpperBound))
		{
			throw new IncompleteConfigurationException((object)this, UpperBoundExpressionPosition);
		}
	}

	protected string GetUpperBoundComparisonOperator(bool bInverse)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between Unknown and I4
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Invalid comparison between Unknown and I4
		string result = string.Empty;
		Operator comparisonUpperBound = _comparisonUpperBound;
		if ((int)comparisonUpperBound == 175)
		{
			result = ((!bInverse) ? "<" : ">");
		}
		else if ((int)comparisonUpperBound == 177)
		{
			result = ((!bInverse) ? "<=" : ">=");
		}
		return result;
	}

	protected string GetLowerBoundComparisonOperator(bool bInverse)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between Unknown and I4
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Invalid comparison between Unknown and I4
		string result = string.Empty;
		Operator comparisonLowerBound = _comparisonLowerBound;
		if ((int)comparisonLowerBound == 175)
		{
			result = ((!bInverse) ? "<" : ">");
		}
		else if ((int)comparisonLowerBound == 177)
		{
			result = ((!bInverse) ? "<=" : ">=");
		}
		return result;
	}

	private static Operator DetermineComparisonOperator(string stCsvData, List<IMessage> lstErrors, int iRow, int iColumn)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		Operator result = (Operator)175;
		if ("<".Equals(stCsvData))
		{
			result = (Operator)175;
		}
		else if ("<=".Equals(stCsvData))
		{
			result = (Operator)177;
		}
		else
		{
			string arg = string.Format("{0}, {1}", "<", "<=");
			string stMessage = string.Format(Strings.ImportUnknownComparisonOperator_Error, stCsvData, arg);
			lstErrors.Add((IMessage)(object)new AlarmImportMessage(stMessage, (Severity)2, iRow, iColumn));
		}
		return result;
	}
}
