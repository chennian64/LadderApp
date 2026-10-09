using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCSurrogateImplementationsCollector : ISFCElementVisitor
{
	private LStringBuilder _sbImpl = new LStringBuilder();

	public static readonly string DUMMY_VAR = "__srg";

	public static string SurrogateDeclaration
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("{implicit on}\r\nVAR\r\n");
			lStringBuilder.Append("{attribute 'hide'}\r\n");
			lStringBuilder.AppendFormat("{0}: BOOL;\r\n", DUMMY_VAR);
			lStringBuilder.Append("END_VAR\r\n{implicit off}\r\n");
			return lStringBuilder.ToString();
		}
	}

	public string SurrogateImplementation => _sbImpl.ToString();

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		_sbImpl.AppendFormat("{0} := {1}{2};\r\n", DUMMY_VAR, Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfctrans).Name).Id), ((ISFCElement)sfctrans).Name.Value.Value);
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
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcaa).Name);
		_sbImpl.AppendFormat("\t{0}{1} := {2};\r\n", Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfcaa).Name).Id), identifier, DUMMY_VAR);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
