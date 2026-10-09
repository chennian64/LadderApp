using System.Globalization;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCDefaultIdentifierCreator : ISFCElementVisitor
{
	private int _iIdentifierNumber;

	private string _stPrefixOrg;

	private string _stPrefix;

	private string _stSuffix = string.Empty;

	private DefaultIdentifierType _dit;

	public string DefaultIdentifier => BuildDefaultIdentifier(_iIdentifierNumber);

	public string Prefix => _stPrefixOrg;

	public string Suffix
	{
		get
		{
			return _stSuffix;
		}
		set
		{
			_stSuffix = value;
		}
	}

	public int DefaultIdentifierNumber => _iIdentifierNumber;

	private void Process(string stElement)
	{
		stElement = stElement.Trim().ToUpperInvariant();
		if (!stElement.StartsWith(_stPrefix) || stElement.Length <= _stPrefix.Length)
		{
			return;
		}
		string text = stElement.Substring(_stPrefix.Length);
		if (!string.IsNullOrEmpty(_stSuffix))
		{
			int num = text.IndexOf('_');
			if (num > 0 && num < text.Length)
			{
				text = text.Substring(0, num);
			}
		}
		int num2 = 0;
		for (num2 = 0; num2 < text.Length && char.IsDigit(text[num2]); num2++)
		{
		}
		if (num2 >= text.Length)
		{
			int num3 = int.Parse(text, NumberStyles.None);
			if (num3 >= _iIdentifierNumber)
			{
				_iIdentifierNumber = num3 + 1;
			}
		}
	}

	public SFCDefaultIdentifierCreator(DefaultIdentifierType dit)
	{
		_iIdentifierNumber = 0;
		_dit = dit;
		switch (_dit)
		{
		case DefaultIdentifierType.Macro:
			_stPrefixOrg = "Macro";
			break;
		case DefaultIdentifierType.Branch:
			_stPrefixOrg = "Branch";
			break;
		case DefaultIdentifierType.Step:
			_stPrefixOrg = "Step";
			break;
		case DefaultIdentifierType.Transition:
			_stPrefixOrg = "Trans";
			break;
		}
		_stPrefix = _stPrefixOrg.ToUpperInvariant();
	}

	public string BuildDefaultIdentifier(int iNumber)
	{
		return string.Format("{0}{1}{2}", _stPrefixOrg, iNumber.ToString("d"), _stSuffix);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (_dit == DefaultIdentifierType.Step || _dit == DefaultIdentifierType.Macro || _dit == DefaultIdentifierType.Branch)
		{
			Process(((ISFCElement)sfcbranch).Name.Value.Value);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		if (_dit == DefaultIdentifierType.Transition)
		{
			Process(((ISFCElement)sfctrans).Name.Value.Value);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		if (_dit == DefaultIdentifierType.Step || _dit == DefaultIdentifierType.Macro || _dit == DefaultIdentifierType.Branch)
		{
			Process(((ISFCElement)sfcstep).Name.Value.Value);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		if (_dit == DefaultIdentifierType.Step || _dit == DefaultIdentifierType.Macro || _dit == DefaultIdentifierType.Branch)
		{
			Process(((ISFCElement)sfcmacro).Name.Value.Value);
		}
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
