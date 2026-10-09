using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCTextsCollector : ISFCElementVisitor
{
	private LList<SearchableTextBlock> _searchableTextBlocks = new LList<SearchableTextBlock>();

	private ISFCImplementationObject _impl;

	public SearchableTextBlock[] TextBlocks => _searchableTextBlocks.ToArray();

	public SFCTextsCollector(ISFCImplementationObject impl)
	{
		_impl = impl;
	}

	private void Process(ISFCElement element, ISFCAttribute attribute)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		ISFCAttributeDescription attributeDescription = _impl.GetAttributeDescription(attribute.AttributeId);
		if (attributeDescription == null || !attributeDescription.Hidden)
		{
			SearchableTextBlock val = default(SearchableTextBlock);
			val.Text = attribute.Value.Value;
			if (string.IsNullOrEmpty(val.Text))
			{
				val.Text = null;
			}
			val.PositionIds = new long[2]
			{
				((ISFCItem)element).Id,
				((ISFCItem)attribute).Id
			};
			val.PositionOffsets = new int[2];
			_searchableTextBlocks.Add(val);
		}
	}

	private void Process(ISFCAttribute attribute)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		ISFCAttributeDescription attributeDescription = _impl.GetAttributeDescription(attribute.AttributeId);
		ISFCAttributeDescription2 val = (ISFCAttributeDescription2)(object)((attributeDescription is ISFCAttributeDescription2) ? attributeDescription : null);
		if (val == null || val.EditorVisibilityHint)
		{
			SearchableTextBlock val2 = default(SearchableTextBlock);
			val2.Text = attribute.Value.Value;
			if (string.IsNullOrEmpty(val2.Text))
			{
				val2.Text = null;
			}
			val2.PositionIds = new long[1] { ((ISFCItem)attribute).Id };
			val2.PositionOffsets = new int[1];
			_searchableTextBlocks.Add(val2);
		}
	}

	private void ProcessAttributes(ISFCElement element, params ISFCAttribute[] excludes)
	{
		LList<ISFCAttribute> lList = new LList<ISFCAttribute>();
		if (excludes != null)
		{
			lList.AddRange(excludes);
		}
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		foreach (ISFCAttribute val in attributes)
		{
			if (lList.IndexOf(val) < 0)
			{
				Process(val);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (sfcbranch.Parallel)
		{
			Process((ISFCElement)(object)sfcbranch, ((ISFCElement)sfcbranch).Name);
			ProcessAttributes((ISFCElement)(object)sfcbranch, ((ISFCElement)sfcbranch).Name);
		}
		else
		{
			ProcessAttributes((ISFCElement)(object)sfcbranch);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCElement)(object)sfctrans, ((ISFCElement)sfctrans).Name);
		ProcessAttributes((ISFCElement)(object)sfctrans, ((ISFCElement)sfctrans).Name);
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
		Process((ISFCElement)(object)sfcstep, ((ISFCElement)sfcstep).Name);
		ProcessAttributes((ISFCElement)(object)sfcstep, ((ISFCElement)sfcstep).Name);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCElement)(object)sfcaa, sfcaa.Qualifier);
		Process((ISFCElement)(object)sfcaa, ((ISFCElement)sfcaa).Name);
		ProcessAttributes((ISFCElement)(object)sfcaa, sfcaa.Qualifier, ((ISFCElement)sfcaa).Name);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCElement)(object)sfcjump, ((ISFCElement)sfcjump).Name);
		ProcessAttributes((ISFCElement)(object)sfcjump, ((ISFCElement)sfcjump).Name);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCElement)(object)sfcmacro, ((ISFCElement)sfcmacro).Name);
		ProcessAttributes((ISFCElement)(object)sfcmacro, ((ISFCElement)sfcmacro).Name);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
