using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCCleaner : ISFCElementVisitor
{
	private SFCEditor _editor;

	private ISFCContainer _parent;

	public SFCCleaner(SFCEditor editor)
	{
		_editor = editor;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		ISFCContainer parent = _parent;
		_parent = (ISFCContainer)(object)sfcsegment;
		for (int num = sfcsegment.ElementCount - 1; num >= 0; num--)
		{
			((ISFCElement)sfcsegment.GetElement(num)).Accept((ISFCElementVisitor)(object)this);
		}
		_parent = parent;
		if (sfcsegment.ElementCount > 0)
		{
			return;
		}
		ISFCContainer parent2 = _parent;
		ISFCBranch val = (ISFCBranch)(object)((parent2 is ISFCBranch) ? parent2 : null);
		if (val == null)
		{
			return;
		}
		int num2 = ((ISFCContainer)val).Find((ISFCElement)(object)sfcsegment);
		if (num2 >= 0)
		{
			if (_editor != null)
			{
				_editor.PerformAction(new RemoveElementAction(_editor, ((ISFCItem)sfcsegment).Id, bSelection: false));
			}
			else
			{
				val.RemoveSegment(num2);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		ISFCContainer parent = _parent;
		_parent = (ISFCContainer)(object)sfcbranch;
		for (int num = sfcbranch.SegmentCount - 1; num >= 0; num--)
		{
			((ISFCElement)sfcbranch.GetSegment(num)).Accept((ISFCElementVisitor)(object)this);
		}
		_parent = parent;
		if (sfcbranch.SegmentCount > 1)
		{
			return;
		}
		ISFCContainer parent2 = _parent;
		ISFCSegment val = (ISFCSegment)(object)((parent2 is ISFCSegment) ? parent2 : null);
		if (val == null)
		{
			return;
		}
		int num2 = ((ISFCContainer)val).Find((ISFCElement)(object)sfcbranch);
		if (num2 < 0)
		{
			return;
		}
		if (sfcbranch.SegmentCount > 0)
		{
			ISFCSegment segment = sfcbranch.GetSegment(0);
			for (int num3 = segment.ElementCount - 1; num3 >= 0; num3--)
			{
				ISFCSegmentElement element = segment.GetElement(num3);
				if (_editor != null)
				{
					_editor.PerformAction(new RemoveElementAction(_editor, ((ISFCItem)element).Id, bSelection: false));
					_editor.PerformAction(new InsertElementAction(_editor, ((ISFCItem)val).Id, num2, (ISFCElement)(object)element, bSelection: false));
				}
				else
				{
					segment.RemoveElement(num3);
					val.InsertElement(num2, element);
				}
			}
		}
		if (_editor != null)
		{
			_editor.PerformAction(new RemoveElementAction(_editor, ((ISFCItem)sfcbranch).Id, bSelection: false));
		}
		else
		{
			((ISFCContainer)val).Remove((ISFCElement)(object)sfcbranch);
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
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
	}
}
