using System;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

public abstract class AbstractCFCText : AbstractCFCItem, ICFCText, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	public abstract bool Modifiable { get; set; }

	public abstract string Text { get; set; }

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override string Declarations => null;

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

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		if (nLength == 0)
		{
			if (bWord)
			{
				int num = TextUtilities.FindWordStart(Text, nOffset, null);
				int num2 = TextUtilities.FindWordEnd(Text, nOffset, null);
				nOffset = (short)num;
				nLength = num2 - num;
				return Text.Substring(nOffset, nLength);
			}
			nOffset = 0;
			nLength = Text.Length;
			return Text;
		}
		if (nLength > Text.Length)
		{
			return Text;
		}
		return Text.Substring(nOffset, nLength);
	}

	public override void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCText)(object)this);
	}
}
