using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCLabelItemCollector : ISFCElementVisitor
{
	private LList<IInputAssistantItem> _iaItems = new LList<IInputAssistantItem>();

	private SFCElementFactory factory = new SFCElementFactory();

	public IInputAssistantItem[] Items => _iaItems.ToArray();

	private void Process(ISFCElement element)
	{
		_iaItems.Add((IInputAssistantItem)(object)new SimpleInputAssistantItem(element.Name.Value.Value.Trim(), factory.GetElementClassIcon(element)));
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (sfcbranch.Parallel)
		{
			Process((ISFCElement)(object)sfcbranch);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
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
		Process((ISFCElement)(object)sfcstep);
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
