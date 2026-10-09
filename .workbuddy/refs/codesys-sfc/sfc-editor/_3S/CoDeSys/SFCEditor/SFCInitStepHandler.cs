#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCInitStepHandler : ISFCElementVisitor
{
	private SFCEditor _editor;

	private SFCInitStepMode _mode;

	private bool _bFirstStep = true;

	private bool _bInitStep;

	private ISFCStep _sfcStepToSkip;

	public bool ContainsInit => _bInitStep;

	public SFCInitStepHandler(SFCEditor editor, SFCInitStepMode mode, ISFCStep sfcStepToSkip = null)
	{
		_mode = mode;
		_editor = editor;
		_sfcStepToSkip = sfcStepToSkip;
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
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		if (_mode == SFCInitStepMode.SetFirst)
		{
			if (sfcstep.InitStep != _bFirstStep)
			{
				ISFCAttribute attribute = ((ISFCAttributeContainer)sfcstep).GetAttribute(Common.GUID_ATTRIBUTE_INITSTEP);
				Debug.Assert(attribute != null);
				_editor.PerformAction(new ChangeAttributeAction(_editor, ((ISFCItem)attribute).Id, _bFirstStep.ToString().ToUpperInvariant(), bSelection: false));
			}
		}
		else if (_mode == SFCInitStepMode.Reset)
		{
			if (sfcstep.InitStep)
			{
				ISFCAttribute attribute2 = ((ISFCAttributeContainer)sfcstep).GetAttribute(Common.GUID_ATTRIBUTE_INITSTEP);
				Debug.Assert(attribute2 != null);
				_editor.PerformAction(new ChangeAttributeAction(_editor, ((ISFCItem)attribute2).Id, false.ToString().ToUpperInvariant(), bSelection: false));
			}
		}
		else if (_mode == SFCInitStepMode.Contains && !_bInitStep && (_sfcStepToSkip == null || ((ISFCItem)_sfcStepToSkip).Id != ((ISFCItem)sfcstep).Id))
		{
			_bInitStep = sfcstep.InitStep;
		}
		_bFirstStep = false;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
