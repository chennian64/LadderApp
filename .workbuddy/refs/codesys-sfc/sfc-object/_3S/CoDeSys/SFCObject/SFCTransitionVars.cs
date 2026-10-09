using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCTransitionVars : ISFCElementVisitor
{
	private int _iTransBranch = -1;

	private LList<string> _listStepFrom = new LList<string>();

	private LList<ISFCTransition> _listCurrentTrans = new LList<ISFCTransition>();

	private LList<int> _listBranches = new LList<int>();

	private LDictionary<ISFCTransition, string> _transitions = new LDictionary<ISFCTransition, string>();

	private LStringBuilder _sbErrors = new LStringBuilder();

	public string ErrorSnippet => _sbErrors.ToString();

	private string GetBranchPrefix(int iBranch)
	{
		LStringBuilder lStringBuilder = new LStringBuilder();
		if (iBranch >= 0)
		{
			lStringBuilder.Append("Branch");
			foreach (int listBranch in _listBranches)
			{
				lStringBuilder.AppendFormat("{0:d}_", listBranch);
			}
			lStringBuilder.Append("_");
		}
		return lStringBuilder.ToString();
	}

	private void SetTransVar(SFCTransition sfctrans, string stStepFrom, string stStepTo)
	{
		LStringBuilder lStringBuilder = new LStringBuilder();
		if (_transitions.TryGetValue((ISFCTransition)(object)sfctrans, out var value))
		{
			lStringBuilder.Append(value);
		}
		lStringBuilder.Append(stStepFrom + "__to__");
		if (stStepTo != null)
		{
			lStringBuilder.Append(stStepTo);
		}
		sfctrans.SetVariableName(lStringBuilder.ToString());
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		bool parallel = sfcbranch.Parallel;
		LList<string> lList = new LList<string>();
		LList<ISFCTransition> lList2 = new LList<ISFCTransition>();
		LList<string> lList3 = new LList<string>();
		LList<ISFCTransition> lList4 = new LList<ISFCTransition>();
		string text = null;
		int count = _listBranches.Count;
		if (!parallel)
		{
			lList.AddRange(_listStepFrom);
			lList2.AddRange(_listCurrentTrans);
			_listBranches.Add(0);
		}
		if (_iTransBranch < 0)
		{
			_iTransBranch = 0;
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			if (!parallel)
			{
				_listStepFrom.Clear();
				_listCurrentTrans.Clear();
				_listStepFrom.AddRange(lList);
				_listCurrentTrans.AddRange(lList2);
				_iTransBranch = i;
				_listBranches[count] = i;
			}
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
			if (!parallel)
			{
				lList3.AddRange(_listStepFrom);
				lList4.AddRange(_listCurrentTrans);
			}
			else if (text == null && _listStepFrom.Count > 0)
			{
				text = _listStepFrom[_listStepFrom.Count - 1];
			}
		}
		if (!parallel)
		{
			_listBranches.RemoveAt(count);
		}
		if (text != null)
		{
			_listStepFrom.Clear();
			_listStepFrom.Add(text);
		}
		else
		{
			_listStepFrom.AddRange(lList3);
		}
		_listCurrentTrans.AddRange(lList4);
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		_listCurrentTrans.Add(sfctrans);
		_transitions[sfctrans] = GetBranchPrefix(_iTransBranch);
		if (_listStepFrom.Count > 0)
		{
			string stStepFrom = _listStepFrom[0];
			SetTransVar(sfctrans as SFCTransition, stStepFrom, null);
		}
		else
		{
			_sbErrors.Append(Common.GetErrorPragma("Error.TransitionNeedsStep", ((ISFCItem)sfctrans).Id));
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcstep).Name);
		if (_listCurrentTrans.Count > 0 && _listCurrentTrans.Count == _listStepFrom.Count)
		{
			for (int i = 0; i < _listCurrentTrans.Count; i++)
			{
				string stStepFrom = _listStepFrom[i];
				SFCTransition sfctrans = _listCurrentTrans[i] as SFCTransition;
				SetTransVar(sfctrans, stStepFrom, identifier);
			}
		}
		_listCurrentTrans.Clear();
		_listStepFrom.Clear();
		_listStepFrom.Add(identifier);
		_iTransBranch = -1;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcjump).Name);
		if (_listCurrentTrans.Count > 0 && _listCurrentTrans.Count == _listStepFrom.Count)
		{
			for (int i = 0; i < _listCurrentTrans.Count; i++)
			{
				string stStepFrom = _listStepFrom[i];
				SFCTransition sfctrans = _listCurrentTrans[i] as SFCTransition;
				SetTransVar(sfctrans, stStepFrom, identifier);
			}
		}
		_listCurrentTrans.Clear();
		_listStepFrom.Clear();
		_iTransBranch = -1;
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
