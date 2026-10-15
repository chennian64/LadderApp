using System;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCObject;

internal class CollectStructuredImplementationSnippetsVisitor : AbstractCFCItemVisitor
{
	private ISequenceStatement _result;

	private ICFCLanguageModelBuilder _builder;

	internal ISequenceStatement Result => _result;

	internal CollectStructuredImplementationSnippetsVisitor(ILanguageModelBuilder5 builder)
	{
		if (builder == null)
		{
			throw new ArgumentNullException("builder");
		}
		_builder = (ICFCLanguageModelBuilder)(object)new CFCLanguageModelBuilder(builder);
		_result = (ISequenceStatement)(object)((ILanguageModelBuilder)builder).CreateSequenceStatement((IExprementPosition)null);
	}

	protected override void DoAction(ICFCElement item)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		IStatement val;
		IStatement val2;
		if (item is ICanProvideStructuredLanguageModel)
		{
			_builder.CurrentItem = (ICFCItem)(object)item;
			val = ((ICanProvideStructuredLanguageModel)item).GetPragmaStatements(_builder);
			val2 = ((ICanProvideStructuredLanguageModel)item).GetStatements(_builder);
			_builder.CurrentItem = null;
		}
		else
		{
			string obj = ((item is ICFCItem2) ? ((ICFCItem2)item).PragmaStatements : null);
			string statements = ((ICFCItem)item).Statements;
			val = (IStatement)(object)((obj != null) ? _builder.ParseSTSnippet(statements) : null);
			val2 = (IStatement)(object)((statements != null) ? _builder.ParseSTSnippet(statements) : null);
		}
		if (val != null)
		{
			_result.AddStatement(val);
		}
		if (val2 != null)
		{
			_result.AddStatement(val2);
		}
	}
}
