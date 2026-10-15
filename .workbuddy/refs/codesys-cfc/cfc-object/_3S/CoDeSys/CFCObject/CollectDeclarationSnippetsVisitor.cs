using System.Collections.Generic;

namespace _3S.CoDeSys.CFCObject;

internal class CollectDeclarationSnippetsVisitor : AbstractCFCItemVisitor
{
	private List<string> _result = new List<string>();

	private bool _bParameterInitializationMethodDeclared;

	internal IEnumerable<string> Result => _result;

	protected override void DoAction(ICFCElement item)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		string declarations = ((ICFCItem)item).Declarations;
		if (declarations != null)
		{
			_result.Add(declarations);
		}
		if (item is ICFCItem6)
		{
			string parameterInitializationDeclaration = ((ICFCItem6)item).ParameterInitializationDeclaration;
			if (!string.IsNullOrEmpty(parameterInitializationDeclaration) && !_bParameterInitializationMethodDeclared)
			{
				_result.Add(parameterInitializationDeclaration);
				_bParameterInitializationMethodDeclared = true;
			}
		}
	}
}
