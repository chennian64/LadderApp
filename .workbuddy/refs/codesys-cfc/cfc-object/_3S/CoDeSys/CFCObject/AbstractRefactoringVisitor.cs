#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal abstract class AbstractRefactoringVisitor : AbstractCFCItemVisitor
{
	protected IDictionary<long, ICrossRefCollection> _dict;

	protected bool _bModified;

	protected ICrossRefCollection _crossRefsInUse;

	protected ICFCImplementationObject _impl;

	protected LHashSet<long> _refactoredItems;

	protected readonly string ST_REFACTOR = "_REFACTOR_";

	public bool Modified => _bModified;

	public AbstractRefactoringVisitor(IDictionary<long, ICrossRefCollection> dict, ICFCImplementationObject impl)
	{
		Debug.Assert(dict != null);
		Debug.Assert(impl != null);
		_dict = dict;
		_bModified = false;
		_impl = impl;
		_refactoredItems = new LHashSet<long>();
	}

	public bool CanChangeText(string stSourceText, string stExpectedText, string stNewText, short nPositionOffset, int nLength)
	{
		if (stSourceText.Equals(stNewText, StringComparison.OrdinalIgnoreCase))
		{
			return false;
		}
		if (stSourceText.Length >= nPositionOffset + nLength)
		{
			return string.Equals(stSourceText.Substring(nPositionOffset, nLength), stExpectedText, StringComparison.OrdinalIgnoreCase);
		}
		return false;
	}

	public void ReplaceText(ICFCText oldText, string stReplacement, short nPositionOffset, int length)
	{
		if (oldText == null)
		{
			throw new ArgumentNullException("oldText");
		}
		string text = oldText.Text;
		text = text.Remove(nPositionOffset, length);
		text = text.Insert(nPositionOffset, stReplacement);
		oldText.Text = text;
		_refactoredItems.Add(((ICFCItem)oldText).Id);
	}
}
