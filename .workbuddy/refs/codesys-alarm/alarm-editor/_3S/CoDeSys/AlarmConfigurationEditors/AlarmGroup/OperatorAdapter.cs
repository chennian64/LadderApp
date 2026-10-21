using System.Collections.Generic;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

public sealed class OperatorAdapter
{
	private Operator _operator;

	private static Dictionary<Operator, string> s_htStringRepresentations;

	internal Operator Operator => _operator;

	static OperatorAdapter()
	{
		s_htStringRepresentations = new Dictionary<Operator, string>();
		s_htStringRepresentations.Add((Operator)179, "=");
		s_htStringRepresentations.Add((Operator)180, "<>");
		s_htStringRepresentations.Add((Operator)175, "<");
		s_htStringRepresentations.Add((Operator)177, "<=");
		s_htStringRepresentations.Add((Operator)176, ">");
		s_htStringRepresentations.Add((Operator)178, ">=");
	}

	private OperatorAdapter(Operator op)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		_operator = op;
	}

	internal static OperatorAdapter CreateInstance(Operator op)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		return new OperatorAdapter(op);
	}

	internal static OperatorAdapter[] CreateInstances(Operator[] operators)
	{
		OperatorAdapter[] array = null;
		if (operators != null)
		{
			array = new OperatorAdapter[operators.Length];
			for (int i = 0; i < operators.Length; i++)
			{
				array[i] = new OperatorAdapter(operators[i]);
			}
		}
		return array;
	}

	public override string ToString()
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		string value = null;
		if (!s_htStringRepresentations.TryGetValue(_operator, out value))
		{
			value = ((object)(Operator)(ref _operator)).ToString();
		}
		return value;
	}

	public override bool Equals(object obj)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		if (obj is OperatorAdapter)
		{
			OperatorAdapter operatorAdapter = (OperatorAdapter)obj;
			return _operator == operatorAdapter._operator;
		}
		return false;
	}

	public override int GetHashCode()
	{
		return ((object)(Operator)(ref _operator)).GetHashCode();
	}
}
