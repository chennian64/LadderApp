using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCObject;

internal class OutputAssignmentExpression : IOutputAssignmentExpression
{
	public IAssignmentExpression AssignmentExpression { get; private set; }

	public bool Negate { get; private set; }

	internal OutputAssignmentExpression(IAssignmentExpression assignmentExpression, bool negate)
	{
		AssignmentExpression = assignmentExpression;
		Negate = negate;
	}
}
