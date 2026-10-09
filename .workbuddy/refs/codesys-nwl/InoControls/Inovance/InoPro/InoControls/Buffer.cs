using System;
using System.Collections.Generic;
using System.Drawing;
using System.Threading;
using Inovance.InoPro.InoControls.SynEd;
using Inovance.InoPro.InoLog;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class Buffer
{
	[Flags]
	private enum Flags
	{
		Dirty = 1,
		ReadOnly = 2,
		UndoInProgress = 4,
		InsideInsert = 8
	}

	private SynEdControl _synEdControl;

	private Properties _properties;

	private ReaderWriterLockSlim _lock = new ReaderWriterLockSlim();

	private ContentManager _contentMgr = new ContentManager();

	private OffsetManager _offsetMgr;

	private RegionManager _regionManager;

	private UndoManager _undoMgr;

	private ITokenMarker _tokenMarker = new DefaultTokenMarker();

	private IFoldHandler _foldHandler = new DummyFoldHandler();

	private FoldVisibilityManager _fvm;

	private Flags _flags;

	private LList<int> _tempList = new LList<int>();

	private bool _bNextLineRequested;

	private bool _bSingleLine;

	private static DummyTokenHandler s_dummyTokenHandler = new DummyTokenHandler();

	public ILinesLevelHandler LinesLevelHandler { get; set; }

	internal SynEdControl SynEdControl
	{
		get
		{
			return _synEdControl;
		}
		set
		{
			_synEdControl = value;
		}
	}

	internal Properties Properties => _properties;

	public bool Dirty
	{
		get
		{
			return GetFlag(Flags.Dirty);
		}
		set
		{
			if (value != GetFlag(Flags.Dirty))
			{
				SetFlag(Flags.Dirty, value);
				if (!value)
				{
					_undoMgr.BufferSaved();
				}
				if (SynEdControl != null)
				{
					SynEdControl.NotifyDirtyChanged();
				}
			}
		}
	}

	public bool ReadOnly
	{
		get
		{
			return GetFlag(Flags.ReadOnly);
		}
		set
		{
			SetFlag(Flags.ReadOnly, value);
		}
	}

	public bool Modifiable
	{
		get
		{
			if (ReadOnly)
			{
				return false;
			}
			if (SynEdControl != null)
			{
				return SynEdControl.NotifyContentModifying();
			}
			return true;
		}
	}

	public int Length => _contentMgr.Length;

	public int LineCount => _offsetMgr.LineCount;

	public bool CanUndo
	{
		get
		{
			if (!ReadOnly)
			{
				return _undoMgr.CanUndo;
			}
			return false;
		}
	}

	public bool CanRedo
	{
		get
		{
			if (!ReadOnly)
			{
				return _undoMgr.CanRedo;
			}
			return false;
		}
	}

	public bool TransactionInProgress
	{
		get
		{
			if (!GetFlag(Flags.UndoInProgress))
			{
				return InsideCompoundAction;
			}
			return true;
		}
	}

	public bool InsideCompoundAction => _undoMgr.InsideCompoundAction;

	public ITokenMarker TokenMarker
	{
		get
		{
			return _tokenMarker;
		}
		set
		{
			if (value != _tokenMarker)
			{
				if (value == null)
				{
					_tokenMarker = new DefaultTokenMarker();
				}
				else
				{
					_tokenMarker = value;
				}
				_offsetMgr.LineInfoChangedFrom(0);
				LineChangedForAnalysisLineLevel(0, _offsetMgr.LineCount);
				if (SynEdControl != null)
				{
					SynEdControl.PropertiesChanged();
				}
			}
		}
	}

	public IFoldHandler FoldHandler
	{
		get
		{
			return _foldHandler;
		}
		set
		{
			if (value != _foldHandler)
			{
				if (value == null)
				{
					_foldHandler = new DummyFoldHandler();
				}
				else
				{
					_foldHandler = value;
				}
				_offsetMgr.LineInfoChangedFrom(0);
				if (SynEdControl != null)
				{
					SynEdControl.PropertiesChanged();
				}
			}
		}
	}

	public MarkRange[] Marks => _offsetMgr.Marks;

	public bool SingleLine
	{
		get
		{
			return _bSingleLine;
		}
		set
		{
			_bSingleLine = value;
			if (_bSingleLine)
			{
				string text = GetText(0, Length);
				Remove(0, Length);
				Insert(0, text);
			}
		}
	}

	internal FoldVisibilityManager FoldVisibilityManager
	{
		get
		{
			return _fvm;
		}
		set
		{
			_fvm = value;
		}
	}

	internal OffsetManager OffsetManager => _offsetMgr;

	public RegionManager RegionManager => _regionManager;

	internal Buffer(Properties properties)
	{
		_properties = properties;
		_offsetMgr = new OffsetManager(this);
		_undoMgr = new UndoManager(this);
		_regionManager = new RegionManager(this);
	}

	public void ReadLock()
	{
		if (!_lock.IsUpgradeableReadLockHeld && !_lock.IsWriteLockHeld)
		{
			_lock.EnterUpgradeableReadLock();
		}
	}

	public void ReadUnlock()
	{
		if (_lock.IsUpgradeableReadLockHeld && !_lock.IsWriteLockHeld)
		{
			_lock.ExitUpgradeableReadLock();
		}
	}

	public void WriteLock()
	{
		if (!_lock.IsWriteLockHeld)
		{
			_lock.EnterWriteLock();
		}
	}

	public void WriteLock(bool isReleaseReaderLock)
	{
		WriteLock();
	}

	public void WriteUnlock()
	{
		if (_lock.IsWriteLockHeld)
		{
			_lock.ExitWriteLock();
		}
	}

	public int FindLineByOffset(int nOffset)
	{
		try
		{
			ReadLock();
			if (nOffset < 0)
			{
				nOffset = 0;
			}
			if (nOffset > Length)
			{
				nOffset = Length;
			}
			return _offsetMgr.FindLineByOffset(nOffset);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public int GetLineStartOffset(int nLine)
	{
		try
		{
			ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			if (nLine == 0)
			{
				return 0;
			}
			return _offsetMgr.GetLineEndOffset(nLine - 1);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public int GetLineEndOffset(int nLine)
	{
		try
		{
			ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			return _offsetMgr.GetLineEndOffset(nLine);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public int GetLineLength(int nLine)
	{
		try
		{
			ReadLock();
			return GetLineEndOffset(nLine) - GetLineStartOffset(nLine) - 1;
		}
		finally
		{
			ReadUnlock();
		}
	}

	public string GetLineText(int nLine)
	{
		try
		{
			ReadLock();
			return GetText(GetLineStartOffset(nLine), GetLineLength(nLine));
		}
		finally
		{
			ReadUnlock();
		}
	}

	public string GetText(int nStart, int nLength)
	{
		try
		{
			ReadLock();
			if (nStart < 0 || nLength < 0 || nStart + nLength > _contentMgr.Length)
			{
				throw new ArgumentOutOfRangeException("nStart, nLength");
			}
			return _contentMgr.GetText(nStart, nLength);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public int Insert(int nOffset, string stText)
	{
		return Insert(nOffset, stText, mergeAction: true);
	}

	public int Insert(int nOffset, string stText, bool mergeAction)
	{
		if (stText == null)
		{
			return 0;
		}
		stText = stText.Replace("\r\n", "\n");
		stText = stText.Replace("\r", "\n");
		if (_bSingleLine)
		{
			stText = stText.Split('\n')[0];
		}
		int length = stText.Length;
		if (length == 0)
		{
			return length;
		}
		if (!Modifiable)
		{
			throw new InvalidOperationException(Strings.TextCannotBeModified);
		}
		try
		{
			WriteLock();
			if (nOffset < 0 || nOffset > _contentMgr.Length)
			{
				throw new ArgumentOutOfRangeException("nOffset");
			}
			_contentMgr.Insert(nOffset, stText);
			_tempList.Clear();
			for (int i = 0; i < length; i++)
			{
				if (stText[i] == '\n')
				{
					_tempList.Add(i);
				}
			}
			if (!GetFlag(Flags.UndoInProgress))
			{
				_undoMgr.ContentInserted(nOffset, length, stText, !GetFlag(Flags.Dirty), mergeAction);
			}
			ContentInserted(nOffset, length, _tempList);
			return length;
		}
		finally
		{
			WriteUnlock();
		}
	}

	public void Remove(int nOffset, int nLength)
	{
		if (nLength == 0)
		{
			return;
		}
		if (!Modifiable)
		{
			throw new InvalidOperationException(Strings.TextCannotBeModified);
		}
		try
		{
			WriteLock();
			if (nOffset < 0 || nLength < 0 || nOffset + nLength > _contentMgr.Length)
			{
				throw new ArgumentOutOfRangeException("nOffset, nLength");
			}
			int num = _offsetMgr.FindLineByOffset(nOffset);
			string text = _contentMgr.GetText(nOffset, nLength);
			int num2 = 0;
			for (int i = 0; i < text.Length; i++)
			{
				if (text[i] == '\n')
				{
					num2++;
				}
			}
			if (!GetFlag(Flags.UndoInProgress))
			{
				_undoMgr.ContentRemoved(nOffset, nLength, text, !GetFlag(Flags.Dirty));
			}
			_contentMgr.Remove(nOffset, nLength);
			ExpandFoldLines(num, num + num2);
			_offsetMgr.ContentRemoved(num, nOffset, num2, nLength);
			if (num2 > 0 && _fvm != null)
			{
				_fvm.Invalidate(num);
			}
			LineChangedForAnalysisLineLevel(num, num, isRemove: true);
			if (SynEdControl != null)
			{
				SynEdControl.NotifyContentRemoved(num, nOffset, num2, nLength);
			}
			Dirty = true;
			_regionManager.Validate(num);
		}
		finally
		{
			WriteUnlock();
		}
	}

	public int Undo()
	{
		if (!Modifiable)
		{
			return -1;
		}
		try
		{
			WriteLock();
			SetFlag(Flags.UndoInProgress, bValue: true);
			int result = _undoMgr.Undo();
			if (SynEdControl != null)
			{
				SynEdControl.TransactionComplete();
			}
			return result;
		}
		finally
		{
			SetFlag(Flags.UndoInProgress, bValue: false);
			WriteUnlock();
		}
	}

	public int Redo()
	{
		if (!Modifiable)
		{
			return -1;
		}
		try
		{
			WriteLock();
			SetFlag(Flags.UndoInProgress, bValue: true);
			int result = _undoMgr.Redo();
			if (SynEdControl != null)
			{
				SynEdControl.TransactionComplete();
			}
			return result;
		}
		finally
		{
			SetFlag(Flags.UndoInProgress, bValue: false);
			WriteUnlock();
		}
	}

	public void BeginCompoundAction()
	{
		try
		{
			WriteLock();
			_undoMgr.BeginCompoundAction();
		}
		finally
		{
			WriteUnlock();
		}
	}

	public void EndCompoundAction()
	{
		try
		{
			WriteLock();
			_undoMgr.EndCompoundAction();
			if (!InsideCompoundAction && SynEdControl != null)
			{
				SynEdControl.TransactionComplete();
			}
		}
		finally
		{
			WriteUnlock();
		}
	}

	public void ClearUndoHistory()
	{
		_undoMgr.Clear();
	}

	public void MarkTokens(int nLine, ITokenHandler tokenHandler, Graphics graphics)
	{
		try
		{
			WriteLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			int num = 0;
			for (int num2 = nLine - 1; num2 >= 0; num2--)
			{
				if (_offsetMgr.IsLineContextValid(num2))
				{
					num = num2;
					break;
				}
			}
			bool bfirstEnter = true;
			for (int i = num; i <= nLine; i++)
			{
				string lineText = GetLineText(i);
				object obj = null;
				object lineContext = _offsetMgr.GetLineContext(i);
				if (i != 0 && _offsetMgr.IsLineContextValid(i - 1))
				{
					obj = _offsetMgr.GetLineContext(i - 1);
				}
				ITokenMarker tokenMarker = _tokenMarker;
				object prevContext = obj;
				ITokenHandler tokenHandler2 = ((i == nLine) ? tokenHandler : s_dummyTokenHandler);
				object context = tokenMarker.MarkTokens(prevContext, lineContext, tokenHandler2, i, lineText, graphics, out _bNextLineRequested);
				_offsetMgr.SetLineContext(i, context);
				if (_bNextLineRequested)
				{
					_offsetMgr.InvalidateLineContext(i + 1, bfirstEnter);
					_synEdControl.TextArea.Invalidate();
					bfirstEnter = false;
				}
			}
		}
		finally
		{
			WriteUnlock();
		}
	}

	public void MarkTokensWithReleaseLock(int nLine, ITokenHandler tokenHandler, Graphics graphics)
	{
		try
		{
			WriteLock(isReleaseReaderLock: true);
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			int num = 0;
			for (int num2 = nLine - 1; num2 >= 0; num2--)
			{
				if (_offsetMgr.IsLineContextValid(num2))
				{
					num = num2;
					break;
				}
			}
			bool bfirstEnter = true;
			for (int i = num; i <= nLine; i++)
			{
				string lineText = GetLineText(i);
				object obj = null;
				object lineContext = _offsetMgr.GetLineContext(i);
				if (i != 0 && _offsetMgr.IsLineContextValid(i - 1))
				{
					obj = _offsetMgr.GetLineContext(i - 1);
				}
				ITokenMarker tokenMarker = _tokenMarker;
				object prevContext = obj;
				ITokenHandler tokenHandler2 = ((i == nLine) ? tokenHandler : s_dummyTokenHandler);
				object context = tokenMarker.MarkTokens(prevContext, lineContext, tokenHandler2, i, lineText, graphics, out _bNextLineRequested);
				_offsetMgr.SetLineContext(i, context);
				if (_bNextLineRequested)
				{
					_offsetMgr.InvalidateLineContext(i + 1, bfirstEnter);
					_synEdControl.TextArea.Invalidate();
					bfirstEnter = false;
				}
			}
		}
		finally
		{
			WriteUnlock();
		}
	}

	public bool GetAndResetNextLineRequested()
	{
		bool bNextLineRequested = _bNextLineRequested;
		_bNextLineRequested = false;
		return bNextLineRequested;
	}

	public void RemoveTrailingWhitespace(int[] lines)
	{
		try
		{
			BeginCompoundAction();
			for (int i = 0; i < lines.Length; i++)
			{
				string lineText = GetLineText(lines[i]);
				if (lineText.Length != 0)
				{
					int num = lineText.Length - 1;
					while (num >= 0 && char.IsWhiteSpace(lineText[num]))
					{
						num--;
					}
					int num2 = lineText.Length - num - 1;
					if (num2 != 0)
					{
						Remove(GetLineEndOffset(lines[i]) - num2 - 1, num2);
					}
				}
			}
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public void ShiftIndentLeft(int[] lines)
	{
		try
		{
			BeginCompoundAction();
			for (int i = 0; i < lines.Length; i++)
			{
				int lineStartOffset = GetLineStartOffset(lines[i]);
				string lineText = GetLineText(lines[i]);
				int leadingWhitespace = TextUtilities.GetLeadingWhitespace(lineText);
				if (leadingWhitespace != 0)
				{
					int tabSize = _properties.TabSize;
					int indentSize = _properties.IndentSize;
					bool noTabs = _properties.NoTabs;
					int nLength = Math.Max(0, TextUtilities.GetLeadingWhitespaceWidth(lineText, tabSize) - indentSize);
					Insert(lineStartOffset + leadingWhitespace, TextUtilities.CreateWhitespace(nLength, (!noTabs) ? tabSize : 0));
					Remove(lineStartOffset, leadingWhitespace);
				}
			}
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public void ShiftIndentRight(int[] lines)
	{
		try
		{
			BeginCompoundAction();
			for (int i = 0; i < lines.Length; i++)
			{
				int lineStartOffset = GetLineStartOffset(lines[i]);
				string lineText = GetLineText(lines[i]);
				int leadingWhitespace = TextUtilities.GetLeadingWhitespace(lineText);
				int tabSize = _properties.TabSize;
				int indentSize = _properties.IndentSize;
				bool noTabs = _properties.NoTabs;
				int nLength = TextUtilities.GetLeadingWhitespaceWidth(lineText, tabSize) + indentSize;
				Insert(lineStartOffset + leadingWhitespace, TextUtilities.CreateWhitespace(nLength, (!noTabs) ? tabSize : 0));
				Remove(lineStartOffset, leadingWhitespace);
			}
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public bool IndentLine(int nLine, bool bCanIncreaseIndent, bool bCanDecreaseIndent)
	{
		string lineText = GetLineText(nLine);
		int num = 0;
		int num2 = 0;
		int tabSize = _properties.TabSize;
		bool noTabs = _properties.NoTabs;
		for (int i = 0; i < lineText.Length; i++)
		{
			if (lineText[i] == ' ')
			{
				num++;
				num2++;
				continue;
			}
			if (lineText[i] != '\t')
			{
				break;
			}
			num++;
			num2 += tabSize - num2 % tabSize;
		}
		int indentForLine = GetIndentForLine(nLine);
		if (indentForLine == -1 || (!bCanDecreaseIndent && indentForLine <= num2) || (!bCanIncreaseIndent && indentForLine >= num2))
		{
			return false;
		}
		try
		{
			BeginCompoundAction();
			int lineStartOffset = GetLineStartOffset(nLine);
			Remove(lineStartOffset, num);
			Insert(lineStartOffset, TextUtilities.CreateWhitespace(indentForLine, (!noTabs) ? tabSize : 0));
			return true;
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public void IndentLines(int nStart, int nEnd)
	{
		try
		{
			BeginCompoundAction();
			for (int i = nStart; i <= nEnd; i++)
			{
				IndentLine(i, bCanIncreaseIndent: true, bCanDecreaseIndent: true);
			}
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public void IndentLines(int[] lines)
	{
		try
		{
			BeginCompoundAction();
			for (int i = 0; i < lines.Length; i++)
			{
				IndentLine(lines[i], bCanIncreaseIndent: true, bCanDecreaseIndent: true);
			}
		}
		finally
		{
			EndCompoundAction();
		}
	}

	public int GetIndentForLine(int nLine)
	{
		if (_synEdControl != null)
		{
			return _tokenMarker.GetIndentForLine(_synEdControl, nLine);
		}
		return -1;
	}

	public int GetVirtualWidth(int nLine, int nColumn)
	{
		try
		{
			ReadLock();
			return TextUtilities.GetVirtualWidth(GetText(GetLineStartOffset(nLine), nColumn), _properties.TabSize);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public int FindOffsetByVirtualColumn(int nLine, int nColumn, out int nTotalVirtualWidth)
	{
		try
		{
			ReadLock();
			return TextUtilities.FindOffsetByVirtualColumn(GetLineText(nLine), _properties.TabSize, nColumn, out nTotalVirtualWidth);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public static int GetVirtualColumn(string stText, int nTabSize, int nColumn)
	{
		int num = 0;
		int num2 = 0;
		for (int i = 0; i < stText.Length; i++)
		{
			if (num >= nColumn)
			{
				return num2;
			}
			num2 = ((stText[i] != '\t') ? (num2 + 1) : (num2 + (nTabSize - num2 % nTabSize)));
			num++;
		}
		return num2;
	}

	public int GetVirtualColumn(int nLine, int nColumn)
	{
		try
		{
			ReadLock();
			return GetVirtualColumn(GetLineText(nLine), _properties.TabSize, nColumn);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public bool IsAtIntermediatePosition(int alternativeColumn, int referenceColumn)
	{
		try
		{
			ReadLock();
			return Math.Abs(alternativeColumn - referenceColumn) < _properties.TabSize;
		}
		finally
		{
			ReadUnlock();
		}
	}

	public void InsertAtColumn(int nLine, int nColumn, string stText)
	{
		try
		{
			WriteLock();
			int num = FindOffsetByVirtualColumn(nLine, nColumn, out var nTotalVirtualWidth);
			if (num == -1)
			{
				num = GetLineEndOffset(nLine) - 1;
				stText = TextUtilities.CreateWhitespace(nColumn - nTotalVirtualWidth, 0) + stText;
			}
			else
			{
				num += GetLineStartOffset(nLine);
			}
			Insert(num, stText);
		}
		finally
		{
			WriteUnlock();
		}
	}

	public bool IsFoldStart(int nLine)
	{
		if (nLine != LineCount - 1)
		{
			return GetFoldLevel(nLine) < GetFoldLevel(nLine + 1);
		}
		return false;
	}

	public int GetFoldStart(int nLine)
	{
		if (nLine == 0)
		{
			return nLine;
		}
		int num = _offsetMgr.GetFoldLevel(nLine);
		int foldLevel = _offsetMgr.GetFoldLevel(nLine - 1);
		if (foldLevel < num)
		{
			return nLine - 1;
		}
		if (foldLevel > num)
		{
			num++;
		}
		for (int num2 = nLine - 1; num2 >= 0; num2--)
		{
			if (_offsetMgr.GetFoldLevel(num2) < num)
			{
				return num2;
			}
		}
		return nLine;
	}

	public int GetParentLine(int nLine)
	{
		int foldLevel = _offsetMgr.GetFoldLevel(nLine);
		for (int num = nLine - 1; num >= 0; num--)
		{
			if (_offsetMgr.GetFoldLevel(num) < foldLevel)
			{
				return num;
			}
		}
		return nLine;
	}

	public void InvalidateCachedFoldLevels()
	{
		_offsetMgr.LineInfoChangedFrom(0);
		if (_fvm != null)
		{
			_fvm.Invalidate(0);
		}
		if (SynEdControl != null)
		{
			SynEdControl.NotifyFoldLevelChanged(0, LineCount);
		}
	}

	public int GetFoldLevel(int nLine)
	{
		try
		{
			ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			return _offsetMgr.GetFoldLevel(nLine);
		}
		finally
		{
			ReadUnlock();
		}
	}

	public void GetFoldAtLine(int nLine, out int nStartLine, out int nEndLine)
	{
		if (IsFoldStart(nLine))
		{
			nStartLine = nLine;
			int foldLevel = GetFoldLevel(nStartLine);
			for (int i = nLine + 1; i < LineCount; i++)
			{
				if (GetFoldLevel(i) <= foldLevel)
				{
					nEndLine = i;
					return;
				}
			}
			nEndLine = LineCount - 1;
		}
		else
		{
			nStartLine = nLine;
			nEndLine = nLine;
			int foldLevel2 = GetFoldLevel(nLine);
			while (GetFoldLevel(nStartLine) >= foldLevel2 && nStartLine != 0)
			{
				nStartLine--;
			}
			while (GetFoldLevel(nEndLine) >= foldLevel2)
			{
				nEndLine++;
				if (nEndLine == LineCount)
				{
					break;
				}
			}
			nEndLine--;
		}
		while (GetLineLength(nEndLine) == 0 && nEndLine > nStartLine)
		{
			nEndLine--;
		}
	}

	public MarkRange AddMark(int nOffset, int nLength)
	{
		MarkRange result = _offsetMgr.AddMark(nOffset, nLength);
		if (SynEdControl != null)
		{
			SynEdControl.NotifyMarkInserted(nOffset, nLength);
		}
		return result;
	}

	public void RemoveMark(int nOffset, int nLength)
	{
		_offsetMgr.RemoveMark(nOffset, nLength);
		if (SynEdControl != null)
		{
			SynEdControl.NotifyMarkRemoved(nOffset, nLength);
		}
	}

	public void ClearMarks()
	{
		MarkRange[] marks = _offsetMgr.Marks;
		_offsetMgr.ClearMarks();
		if (SynEdControl != null)
		{
			MarkRange[] array = marks;
			foreach (MarkRange markRange in array)
			{
				SynEdControl.NotifyMarkRemoved(markRange.Offset, markRange.Length);
			}
		}
	}

	private bool GetFlag(Flags flag)
	{
		return (_flags & flag) != 0;
	}

	private void SetFlag(Flags flag, bool bValue)
	{
		if (bValue)
		{
			_flags |= flag;
		}
		else
		{
			_flags &= ~flag;
		}
	}

	private void ContentInserted(int nOffset, int nLength, IList<int> endOffsetList)
	{
		bool flag = false;
		if (SynEdControl != null)
		{
			flag = !SynEdControl.NotifyContentModifying();
		}
		if (flag)
		{
			return;
		}
		try
		{
			SetFlag(Flags.InsideInsert, bValue: true);
			int num = _offsetMgr.FindLineByOffset(nOffset);
			if (_fvm != null && !_fvm.IsLineVisible(num + 1))
			{
				_fvm.ExpandFold(num, bFully: false);
			}
			int count = endOffsetList.Count;
			_offsetMgr.ContentInserted(num, nOffset, count, nLength, endOffsetList);
			if (count > 0 && _fvm != null)
			{
				_fvm.Invalidate(num);
			}
			LineChangedForAnalysisLineLevel(num, num + count);
			Dirty = true;
			if (SynEdControl != null && !SynEdControl.IsDisposed)
			{
				SynEdControl.NotifyContentInserted(num, nOffset, count, nLength);
			}
		}
		finally
		{
			SetFlag(Flags.InsideInsert, bValue: false);
		}
	}

	public int GetOpenRegions(int nLine)
	{
		return _regionManager.GetOpenRegions(nLine);
	}

	internal bool IsInFoldArea(int x)
	{
		throw new NotImplementedException();
	}

	public void LineChangedForAnalysisLineLevel(int startLine, int endLine, bool isRemove = false)
	{
		if (TokenMarker == null || TokenMarker is DefaultTokenMarker || LinesLevelHandler == null)
		{
			return;
		}
		try
		{
			if (!isRemove)
			{
				ExpandFoldLines(startLine, endLine);
			}
			if (LinesLevelHandler.TryAnalysisLineLevel(SynEdControl.Text, out var lineLevels) && UpdateLineLevels(lineLevels))
			{
				ProcessCollapsedChanged(startLine, endLine);
			}
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + Environment.NewLine + ex.StackTrace);
		}
	}

	private bool UpdateLineLevels(int[] lineLevels)
	{
		bool flag = false;
		for (int i = 0; i < LineCount; i++)
		{
			int num = lineLevels[i] * Properties.TabSize;
			if (!flag && OffsetManager.GetFoldLevel(i) != num)
			{
				flag = true;
			}
			OffsetManager.SetFoldLevel(i, num);
		}
		return flag;
	}

	private void ExpandFoldLines(int startLine, int endLine)
	{
		try
		{
			List<int> list = new List<int>();
			if (_offsetMgr.LineCount > startLine)
			{
				list.Add(GetFoldStart(startLine));
			}
			if (_offsetMgr.LineCount > endLine)
			{
				list.Add(GetFoldStart(endLine));
			}
			foreach (int item in list)
			{
				if (_offsetMgr.IsExplicitlyCollapsed(item))
				{
					FoldVisibilityManager.ExpandFold(item, bFully: false);
				}
			}
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + Environment.NewLine + ex.StackTrace);
		}
	}

	private void ProcessCollapsedChanged(int startLine, int endLine)
	{
		int foldStart = GetFoldStart(startLine);
		if (_offsetMgr.IsExplicitlyCollapsed(foldStart))
		{
			FoldVisibilityManager.ExpandFold(foldStart, bFully: false);
		}
		for (int i = endLine; i < LineCount - 1; i++)
		{
			if (_offsetMgr.GetFoldLevel(i) >= _offsetMgr.GetFoldLevel(i + 1) && _offsetMgr.IsExplicitlyCollapsed(i))
			{
				FoldVisibilityManager.ExpandFold(GetParentLine(i), bFully: false);
				break;
			}
		}
		SynEdControl.FoldStructureChanged();
	}
}
