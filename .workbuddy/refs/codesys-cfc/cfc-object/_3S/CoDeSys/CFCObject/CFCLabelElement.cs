using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{0ED44292-0B2C-49ee-B8BF-907DDCA2ABD0}")]
[StorageVersion("3.3.0.0")]
public class CFCLabelElement : AbstractCFCElement
{
	private ICFCItemList _texts;

	public override int MinInputPinCount => 0;

	public override int MaxInputPinCount => 0;

	public override int MinOutputPinCount => 0;

	public override int MaxOutputPinCount => 0;

	public override bool HasEnEno => false;

	public override bool EnEno
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public override KindOfCall KindOfCall
	{
		get
		{
			return (KindOfCall)0;
		}
		set
		{
		}
	}

	public override ICFCItemList Inputs => (ICFCItemList)(object)CFCItemList.Empty;

	public override ICFCItemList Outputs => (ICFCItemList)(object)CFCItemList.Empty;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => null;

	public override ICFCItemList Items => null;

	public override string Declarations => null;

	public override string Statements => $"{base.PositionPragma}{Text.Text}:";

	public override string StatementsNoErrors => Text.Text;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => true;

	public override IInputAssistantCategory[] InputAssistantCategories => null;

	[DefaultSerialization("Text")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCText Text
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCText)_texts[0];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_texts.Count == 0)
			{
				_texts.Add((ICFCItem)(object)value);
			}
			else
			{
				_texts[0] = (ICFCItem)(object)value;
			}
		}
	}

	public CFCLabelElement()
	{
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Text = (ICFCText)(object)new CFCText();
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		return (IStatement)(object)builder.CreateLabelStatement(Text.Text);
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		return null;
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		return null;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		return false;
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return null;
	}
}
