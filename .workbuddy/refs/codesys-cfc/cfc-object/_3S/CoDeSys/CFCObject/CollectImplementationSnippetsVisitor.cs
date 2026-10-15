using System.Collections.Generic;

namespace _3S.CoDeSys.CFCObject;

internal class CollectImplementationSnippetsVisitor : AbstractCFCItemVisitor
{
	private List<string> _result = new List<string>();

	internal IEnumerable<string> Result => _result;

	protected override void DoAction(ICFCElement item)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		string text = ((item is ICFCItem2) ? ((ICFCItem2)item).PragmaStatements : null);
		if (text != null)
		{
			_result.Add(text);
		}
		string statements = ((ICFCItem)item).Statements;
		if (statements != null)
		{
			_result.Add(statements);
		}
	}
}
