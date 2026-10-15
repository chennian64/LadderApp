using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{D51129F5-DF27-4886-99D1-C564D2E2C1F6}")]
[StorageVersion("3.3.0.0")]
public class CFCInputElement : AbstractCFCElement
{
	private ICFCItemList _outputs;

	private ICFCItemList _texts;

	public override int MinInputPinCount => 0;

	public override int MaxInputPinCount => 0;

	public override int MinOutputPinCount => 1;

	public override int MaxOutputPinCount => 1;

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

	public override ICFCItemList Outputs => _outputs;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => null;

	public override ICFCItemList Items => null;

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => GetExpression(0);

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => GetInputAssistantCategories();

	[DefaultSerialization("Output")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCPin Output
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCPin)_outputs[0];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_outputs.Count == 0)
			{
				_outputs.Add((ICFCItem)(object)value);
			}
			else
			{
				_outputs[0] = (ICFCItem)(object)value;
			}
		}
	}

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

	public CFCInputElement()
	{
		_outputs = (ICFCItemList)(object)new CFCItemList();
		_outputs.Owner = this;
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Output = (ICFCPin)(object)new CFCOutputPin();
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
		return null;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		if (nIndex == 0)
		{
			if (Output.Negated)
			{
				return $"NOT({base.PositionPragma}{Text.Text})";
			}
			return $"{base.PositionPragma}{Text.Text}";
		}
		return null;
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		if (index == 0 && Text.Text.Length > 0)
		{
			IExpression val = builder.CreateExpression(Text.Text);
			if (Output.Negated)
			{
				val = (IExpression)(object)builder.CreateNegatedExpression(val);
			}
			return val;
		}
		return null;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		return false;
	}

	private IInputAssistantCategory[] GetInputAssistantCategories()
	{
		return (IInputAssistantCategory[])(object)new IInputAssistantCategory[1] { (IInputAssistantCategory)APEnvironment.CreateVariablesInputAssistantCategory() };
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return GetInputAssistantCategories();
	}
}
