using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{9E94943E-4951-4DA7-A4E2-1F1BB71A6228}")]
[StorageVersion("3.5.0.0")]
public class CFCSinkConnectionMark : AbstractCFCElement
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

	public override string PragmaStatements
	{
		get
		{
			GetSourceConnectionMark(out var result, out var ambiguous);
			if (result == null)
			{
				string stError = string.Format(Strings.SourceConnectionMarkNotExisting, Name);
				return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(stError)}";
			}
			if (ambiguous)
			{
				string stError2 = string.Format(Strings.MultipleSourceConnectionMarksExisting, Name);
				return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(stError2)}";
			}
			return null;
		}
	}

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[1]
	{
		new ConnectionMarksInputAssistantCategory()
	};

	internal string Name
	{
		get
		{
			if (Text == null)
			{
				return null;
			}
			return Text.Text;
		}
	}

	[DefaultSerialization("Output")]
	[StorageVersion("3.5.0.0")]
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
	[StorageVersion("3.5.0.0")]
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

	public CFCSinkConnectionMark()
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
		GetSourceConnectionMark(out var result, out var ambiguous);
		if (result == null)
		{
			return builder.CreateErrorStatement(Strings.SourceConnectionMarkNotExisting, new object[1] { Name });
		}
		if (ambiguous)
		{
			return builder.CreateErrorStatement(Strings.MultipleSourceConnectionMarksExisting, new object[1] { Name });
		}
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		if (base.Object == null)
		{
			return null;
		}
		GetSourceConnectionMark(out var result, out var ambiguous);
		if (result == null || ambiguous)
		{
			return null;
		}
		ICFCConnection inputConnection = result.GetInputConnection(0);
		if (inputConnection == null)
		{
			return null;
		}
		return ((ICFCItem)inputConnection).GetExpression(0);
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		if (base.Object == null)
		{
			return null;
		}
		GetSourceConnectionMark(out var result, out var ambiguous);
		if (result == null || ambiguous)
		{
			return null;
		}
		ICFCConnection inputConnection = result.GetInputConnection(0);
		if (inputConnection == null)
		{
			return null;
		}
		return builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		if (base.Object == null)
		{
			return false;
		}
		GetSourceConnectionMark(out var result, out var ambiguous);
		if (result == null || ambiguous)
		{
			return false;
		}
		ICFCConnection inputConnection = result.GetInputConnection(0);
		if (inputConnection == null)
		{
			return false;
		}
		return builder.IsExpressionForItemAnImplicitVariable((ICFCItem)(object)inputConnection, 0);
	}

	private void GetSourceConnectionMark(out CFCSourceConnectionMark result, out bool ambiguous)
	{
		result = null;
		ambiguous = false;
		ICFCImplementationObject @object = base.Object;
		if (@object == null)
		{
			return;
		}
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is CFCSourceConnectionMark && string.Equals(((CFCSourceConnectionMark)(object)item).Name, Name, StringComparison.OrdinalIgnoreCase));
		@object.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		foreach (CFCSourceConnectionMark item in collectItemsVisitor.Result)
		{
			if (result == null)
			{
				result = item;
			}
			else
			{
				ambiguous = true;
			}
		}
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return InputAssistantCategories;
	}
}
