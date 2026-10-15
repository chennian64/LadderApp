using System;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class CollectStructuredDeclarationSnippetsVisitor : AbstractCFCItemVisitor
{
	private ISequenceStatement _result;

	private ICFCLanguageModelBuilder _builder;

	private bool _bParameterInitializationMethodDeclared;

	private LList<string> _instancesWithParameters = new LList<string>();

	internal ISequenceStatement Result => _result;

	internal CollectStructuredDeclarationSnippetsVisitor(ILanguageModelBuilder5 builder)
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
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		ISequenceStatement val = null;
		IStatement val2;
		if (item is ICanProvideStructuredLanguageModel)
		{
			_builder.CurrentItem = (ICFCItem)(object)item;
			val2 = ((ICanProvideStructuredLanguageModel)item).GetDeclarations(_builder);
			if (item is ICFCElement4 && ((ICFCElement4)((item is ICFCElement4) ? item : null)).UsesParameterInitialization && item is ICanProvideStructuredLanguageModel2 && _builder is ICFCLanguageModelBuilder4 && !_bParameterInitializationMethodDeclared)
			{
				ICanProvideStructuredLanguageModel2 val3 = (ICanProvideStructuredLanguageModel2)item;
				ICFCLanguageModelBuilder builder = _builder;
				val = val3.GetStructuredParameterInitializationDeclaration((ICFCLanguageModelBuilder4)(object)((builder is ICFCLanguageModelBuilder4) ? builder : null));
			}
			_builder.CurrentItem = null;
		}
		else
		{
			string declarations = ((ICFCItem)item).Declarations;
			val2 = (IStatement)(object)((declarations != null) ? _builder.ParseInterfaceSnippet(declarations) : null);
		}
		if (val2 != null)
		{
			_result.AddStatement(val2);
		}
		if (val != null)
		{
			_result.AddStatement((IStatement)(object)val);
			_bParameterInitializationMethodDeclared = true;
		}
	}
}
