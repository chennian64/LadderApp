using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class HysteresisSupportingObservation : ExpressionObservation, IHysteresisSupportingObservation, IExpressionObservation, IObservationType, IConfigurable
{
	[DefaultSerialization("Hysteresis")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stHysteresis;

	public string Hysteresis
	{
		get
		{
			return _stHysteresis;
		}
		set
		{
			_stHysteresis = value;
		}
	}

	public abstract string GetHysteresisConsideringExpression(string stMessageGuidPragma, EditorPosition tablePosition);

	public override ICollection<string> DetermineExpressions()
	{
		List<string> list = new List<string>();
		list.AddRange(base.DetermineExpressions());
		Utils.AddExpression(list, _stHysteresis, EKindOfLiteral.Numeric);
		return list;
	}

	protected string GetExpressionForHysteresisExpression(string stPositionPragma)
	{
		string text = _stExpression;
		if (CompilerVersions.GE_V35)
		{
			text = $"ANY_TO_REAL({stPositionPragma}{text})";
		}
		return text;
	}

	protected string GetUpperLimitHysteresisExpression(string stExpressionPragma, string stComparisonOperator, string stHysteresisExpressionPragma, string stExpressionToComparePragma, string stExpressionToCompare)
	{
		string text = string.Format("{1} {2} ((100.0 - {3}{4}) / 100.0) * {5}{6}", stExpressionPragma, GetExpressionForHysteresisExpression(stExpressionPragma), stComparisonOperator, stHysteresisExpressionPragma, _stHysteresis, stExpressionToComparePragma, stExpressionToCompare);
		string text2 = string.Format("{1} {2} ((100.0 + {3}{4}) / 100.0) * {5}{6}", stExpressionPragma, GetExpressionForHysteresisExpression(stExpressionPragma), stComparisonOperator, stHysteresisExpressionPragma, _stHysteresis, stExpressionToComparePragma, stExpressionToCompare);
		return $"SEL(0 <= {stExpressionToComparePragma}{stExpressionToCompare},{text2},{text})";
	}

	protected string GetLowerLimitHysteresisExpression(string stExpressionPragma, string stComparisonOperator, string stHysteresisExpressionPragma, string stExpressionToComparePragma, string stExpressionToCompare)
	{
		string text = string.Format("{1} {2} ((100.0 + {3}{4}) / 100.0) * {5}{6}", stExpressionPragma, GetExpressionForHysteresisExpression(stExpressionPragma), stComparisonOperator, stHysteresisExpressionPragma, _stHysteresis, stExpressionToComparePragma, stExpressionToCompare);
		string text2 = string.Format("{1} {2} ((100.0 - {3}{4}) / 100.0) * {5}{6}", stExpressionPragma, GetExpressionForHysteresisExpression(stExpressionPragma), stComparisonOperator, stHysteresisExpressionPragma, _stHysteresis, stExpressionToComparePragma, stExpressionToCompare);
		return $"SEL(0 <= {stExpressionToComparePragma}{stExpressionToCompare},{text2},{text})";
	}
}
