using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCGeneratorTrans : SFCGeneratorElement
{
	private string _stTransitionCondition;

	private string _stTransVarTmp;

	private string _stFlags = string.Empty;

	private LList<SFCGeneratorStep> _predecessors = new LList<SFCGeneratorStep>();

	private LList<SFCGeneratorStep> _successors = new LList<SFCGeneratorStep>();

	public string TransitionCondition
	{
		get
		{
			return _stTransitionCondition;
		}
		set
		{
			_stTransitionCondition = value;
		}
	}

	public string TransVarTmp
	{
		get
		{
			return _stTransVarTmp;
		}
		set
		{
			_stTransVarTmp = value;
		}
	}

	public string StepCondition
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			for (int i = 0; i < _predecessors.Count; i++)
			{
				SFCGeneratorStep sFCGeneratorStep = _predecessors[i];
				if (i > 0)
				{
					lStringBuilder.Append(" AND ");
				}
				lStringBuilder.Append(sFCGeneratorStep.Condition);
			}
			return lStringBuilder.ToString();
		}
	}

	public string Flags
	{
		get
		{
			return _stFlags;
		}
		set
		{
			_stFlags = value;
		}
	}

	public void AddPredecessor(SFCGeneratorStep step)
	{
		_predecessors.Add(step);
	}

	public void AddSuccessor(SFCGeneratorStep step)
	{
		_successors.Add(step);
	}

	public override int Generate(LStringBuilder sb, bool bAlternative)
	{
		int num = 0;
		LStringBuilder lStringBuilder = new LStringBuilder();
		LStringBuilder lStringBuilder2 = new LStringBuilder();
		foreach (SFCGeneratorStep predecessor in _predecessors)
		{
			lStringBuilder.Append(predecessor.Deactivation);
		}
		foreach (SFCGeneratorStep successor in _successors)
		{
			lStringBuilder2.Append(successor.Activation);
		}
		if (_stTransVarTmp != null)
		{
			sb.AppendFormat("IF ({0}) AND ({1}) THEN\r\n", TransitionCondition, TransVarTmp);
		}
		else
		{
			sb.AppendFormat("IF ({0}) AND ({1}) THEN\r\n", TransitionCondition, StepCondition);
		}
		sb.Append(_stFlags);
		sb.Append(lStringBuilder);
		sb.Append(lStringBuilder2);
		if (bAlternative)
		{
			sb.Append("ELSE\r\n\t;\r\n");
			num++;
		}
		else
		{
			sb.Append("END_IF\r\n");
		}
		return num;
	}
}
