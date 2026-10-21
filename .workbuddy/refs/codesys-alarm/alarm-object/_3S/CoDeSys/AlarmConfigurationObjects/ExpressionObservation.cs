using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class ExpressionObservation : GenericObject2, IExpressionObservation, IObservationType, IConfigurable, IHasExpression
{
	[DefaultSerialization("Expression")]
	[StorageVersion("3.4.3.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stExpression;

	public string Expression
	{
		get
		{
			return _stExpression;
		}
		set
		{
			_stExpression = value;
		}
	}

	public abstract Operator[] SupportedOperators { get; }

	public abstract string Name { get; }

	public abstract string Details { get; }

	public abstract ObservationType Type { get; }

	public abstract IObservationType NewInstance { get; }

	public virtual ICollection<string> DetermineExpressions()
	{
		List<string> list = (list = new List<string>());
		if (!string.IsNullOrEmpty(_stExpression))
		{
			list.Add(_stExpression);
		}
		return list;
	}

	public abstract SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition);

	public abstract string GetContentString(EditorPosition position);

	public abstract IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup);

	protected abstract string GetAlarmCondition(string stMessageGuidPragma, EditorPosition tablePosition);

	public abstract string GetLanguageModelContribution(string stMessageGuidPragma, EditorPosition tablePosition);

	public void CheckSupportedOperator(Operator op)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between Unknown and I4
		Operator[] supportedOperators = SupportedOperators;
		if (supportedOperators == null)
		{
			return;
		}
		bool flag = false;
		int num = 0;
		while (!flag && num < supportedOperators.Length)
		{
			if ((int)op == (int)supportedOperators[num])
			{
				flag = true;
			}
			else
			{
				num++;
			}
		}
		if (!flag)
		{
			throw new ArgumentException(string.Format(Strings.UnsupportedOperator_Error, op, Name));
		}
	}

	protected bool CheckOperatorExpression(string stExpression, out IOperatorExpression operatorExpression)
	{
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stExpression, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IExpression val2 = ((IParser2)((obj is IParser2) ? obj : null)).ParseExpression();
		bool flag = val2 != null;
		operatorExpression = null;
		if (flag)
		{
			operatorExpression = (IOperatorExpression)(object)((val2 is IOperatorExpression) ? val2 : null);
			flag = operatorExpression != null;
		}
		if (flag)
		{
			try
			{
				CheckSupportedOperator(operatorExpression.Code);
			}
			catch (ArgumentException)
			{
				flag = false;
			}
		}
		return flag;
	}

	protected void CheckRequiredColumnsAvailable(string[] stCsvData, List<IMessage> lstErrors, int iRow, int iColumn, int iCountColumnsNeeded)
	{
		if (stCsvData.Length < iCountColumnsNeeded)
		{
			lstErrors.Add((IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportNotEnoughColumns_Error, iCountColumnsNeeded), (Severity)2, iRow, iColumn));
		}
	}

	protected void CheckForUnusedDetailColumns(string[] stCsvData, List<IMessage> lstErrors, int iRow, int iColumn, int iSourceIndex)
	{
		while (iSourceIndex < stCsvData.Length)
		{
			if (!string.IsNullOrEmpty(stCsvData[iSourceIndex]))
			{
				lstErrors.Add((IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnusedToken_Error, stCsvData[iSourceIndex]), (Severity)4, iRow, iColumn, iSourceIndex));
			}
			iSourceIndex++;
		}
	}
}
