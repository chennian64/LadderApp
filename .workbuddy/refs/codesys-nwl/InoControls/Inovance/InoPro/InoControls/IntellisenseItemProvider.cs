using System;
using System.Collections;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class IntellisenseItemProvider
{
	private IntelliSenseItem[] _items;

	private LList<IntelliSenseItem> _filteredItems;

	private LList<string> _availableScopes;

	private int _currentScopeFilterIndex;

	private bool _bEnableFilter;

	private bool _bScopeFilterReturnedNull;

	private string stScopeAll = Strings.IntellisenseView_FilterName_All;

	private bool _bScopeRecentlyChanged;

	internal string LastSearchText { get; set; }

	internal string LastSelectedText { get; set; }

	internal bool IsFilterActive
	{
		get
		{
			if (_bEnableFilter)
			{
				return _filteredItems.Count > 0;
			}
			return false;
		}
	}

	private bool IsFilterEnabled => _bEnableFilter;

	internal int ItemCount
	{
		get
		{
			if (_bScopeFilterReturnedNull && _filteredItems.Count == 0)
			{
				return 0;
			}
			if (IsFilterActive)
			{
				return _filteredItems.Count;
			}
			return _items.Length;
		}
	}

	internal bool ScopeChanged
	{
		get
		{
			bool bScopeRecentlyChanged = _bScopeRecentlyChanged;
			_bScopeRecentlyChanged = false;
			return bScopeRecentlyChanged;
		}
		private set
		{
			_bScopeRecentlyChanged = value;
		}
	}

	internal int ScopeCount => _availableScopes.Count;

	internal IEnumerable RegisteredScopes => _availableScopes;

	public IntellisenseItemProvider(IntelliSenseItem[] items, bool bEnableFiltering)
	{
		_items = items;
		_filteredItems = new LList<IntelliSenseItem>();
		_bEnableFilter = bEnableFiltering;
		LastSearchText = string.Empty;
		LastSelectedText = string.Empty;
		_currentScopeFilterIndex = 0;
		_availableScopes = new LList<string>();
		_availableScopes.Add(stScopeAll);
		foreach (IntelliSenseItem intelliSenseItem in items)
		{
			if (intelliSenseItem.FilterScopes == null)
			{
				continue;
			}
			string[] filterScopes = intelliSenseItem.FilterScopes;
			foreach (string text in filterScopes)
			{
				if (!string.IsNullOrEmpty(text) && !_availableScopes.Contains(text))
				{
					_availableScopes.Add(text);
				}
			}
		}
	}

	internal IEnumerable GetEnumerable()
	{
		if (_filteredItems.Count != 0)
		{
			return _filteredItems;
		}
		return _items;
	}

	internal IntelliSenseItem GetItemAtIndex(int index)
	{
		if (index < 0 || (_bScopeFilterReturnedNull && _filteredItems.Count == 0))
		{
			return new IntelliSenseItem(null, null, "<< ??? >>", "", null, null);
		}
		if (IsFilterActive)
		{
			if (index > _filteredItems.Count - 1)
			{
				index = _filteredItems.Count - 1;
			}
			return _filteredItems[index];
		}
		if (index >= _items.Length)
		{
			index = _items.Length - 1;
		}
		return _items[index];
	}

	internal void HighlightSearchString(int currentIndex, Font font, Rectangle currentTextRectangle, TextFormatFlags formatFlags, Graphics g, Brush highlightBrush)
	{
		if (IsFilterActive)
		{
			int num = -1;
			string mainText = _filteredItems[currentIndex].MainText;
			num = mainText.IndexOf(LastSearchText, StringComparison.OrdinalIgnoreCase);
			if (num >= 0 && LastSearchText.Length > 1)
			{
				string text = mainText.Substring(0, num);
				string text2 = mainText.Substring(num, LastSearchText.Length);
				int num2 = System.Windows.Forms.TextRenderer.MeasureText("<" + text + ">", font, currentTextRectangle.Size, formatFlags).Width - System.Windows.Forms.TextRenderer.MeasureText("<>", font, currentTextRectangle.Size, formatFlags).Width;
				int width = System.Windows.Forms.TextRenderer.MeasureText("<" + text2 + ">", font, currentTextRectangle.Size, formatFlags).Width - System.Windows.Forms.TextRenderer.MeasureText("<>", font, currentTextRectangle.Size, formatFlags).Width;
				Rectangle rect = new Rectangle(currentTextRectangle.X + num2, currentTextRectangle.Y + 2, width, currentTextRectangle.Height - 2);
				rect.Intersect(currentTextRectangle);
				g.FillRectangle(highlightBrush, rect);
			}
		}
	}

	private void ResetFilter()
	{
		_filteredItems.Clear();
	}

	private void AdaptFilter(string stSearchString, out bool bRefreshControl, bool bScopeChanged)
	{
		bRefreshControl = false;
		int count = _filteredItems.Count;
		if (bScopeChanged)
		{
			_filteredItems.Clear();
			IntelliSenseItem[] items = _items;
			foreach (IntelliSenseItem intelliSenseItem in items)
			{
				if (IsItemPartOfCurrentScope(intelliSenseItem))
				{
					if (stSearchString.Length < 2)
					{
						_filteredItems.Add(intelliSenseItem);
					}
					else if (intelliSenseItem.MainText.IndexOf(stSearchString, StringComparison.OrdinalIgnoreCase) >= 0)
					{
						_filteredItems.Add(intelliSenseItem);
					}
				}
			}
			bRefreshControl = true;
			_bScopeFilterReturnedNull = _filteredItems.Count == 0;
		}
		else if (!IsFilterActive)
		{
			IntelliSenseItem[] items = _items;
			foreach (IntelliSenseItem intelliSenseItem2 in items)
			{
				if (IsItemPartOfCurrentScope(intelliSenseItem2))
				{
					if (stSearchString.Length < 2)
					{
						_filteredItems.Add(intelliSenseItem2);
					}
					else if (intelliSenseItem2.MainText.IndexOf(stSearchString, StringComparison.OrdinalIgnoreCase) >= 0)
					{
						_filteredItems.Add(intelliSenseItem2);
					}
				}
			}
		}
		else
		{
			LList<IntelliSenseItem> lList = new LList<IntelliSenseItem>();
			lList.AddRange(_filteredItems);
			for (int num = _filteredItems.Count - 1; num >= 0; num--)
			{
				if (_filteredItems[num].MainText.IndexOf(stSearchString, StringComparison.OrdinalIgnoreCase) < 0)
				{
					_filteredItems.RemoveAt(num);
				}
			}
			if (_filteredItems.Count == 0)
			{
				_filteredItems.AddRange(lList);
			}
		}
		if (count != _filteredItems.Count || bScopeChanged)
		{
			bRefreshControl = true;
		}
	}

	internal void CheckFilter(string stSearchString, out bool bRefreshControl, bool bScopeChanged)
	{
		bRefreshControl = false;
		if (IsFilterEnabled)
		{
			if (LastSearchText.Length > stSearchString.Length)
			{
				ResetFilter();
			}
			if ((stSearchString.Length > 1 || bScopeChanged || _currentScopeFilterIndex != 0) && (stSearchString.Length != 1 || _currentScopeFilterIndex != 0))
			{
				AdaptFilter(stSearchString, out bRefreshControl, bScopeChanged);
				return;
			}
			ResetFilter();
			bRefreshControl = true;
		}
	}

	private bool IsItemPartOfCurrentScope(IntelliSenseItem item)
	{
		string text = CurrentScopeName();
		if (text == stScopeAll)
		{
			return true;
		}
		if (item.FilterScopes != null)
		{
			string[] filterScopes = item.FilterScopes;
			for (int i = 0; i < filterScopes.Length; i++)
			{
				if (filterScopes[i] == text)
				{
					return true;
				}
			}
		}
		return false;
	}

	internal void UpdateScopeFilter(int filterindex)
	{
		_currentScopeFilterIndex = filterindex;
		ScopeChanged = true;
	}

	internal string CurrentScopeName()
	{
		if (_availableScopes.Count > _currentScopeFilterIndex && _currentScopeFilterIndex >= 0)
		{
			return _availableScopes[_currentScopeFilterIndex];
		}
		return "";
	}

	internal void DetermineNavigation(out bool bLeft, out bool bRight, out int currentItemCounter)
	{
		if (_currentScopeFilterIndex == 0)
		{
			bLeft = false;
			bRight = true;
		}
		else if (_currentScopeFilterIndex == _availableScopes.Count - 1)
		{
			bLeft = true;
			bRight = false;
		}
		else
		{
			bLeft = true;
			bRight = true;
		}
		currentItemCounter = _currentScopeFilterIndex + 1;
	}
}
