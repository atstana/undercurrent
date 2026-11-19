// Copyright (c) 2026 atstana
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)

module;
#include <concepts>
#include <functional>
#include <iterator>
#include <type_traits>

export module uc.iterator:iteration;
import :misc;
import :segmented_iterator;
import uc.concepts;
import uc.tag_invoke;

namespace uc {
    struct read_and_inc_fn{
        template<std::input_iterator I>
        constexpr std::iter_reference_t<I>
        operator()(I& cur) const {
            if constexpr (tag_invocable<read_and_inc_fn, I&>) {
                static_assert(
                    std::same_as<
                        tag_invoke_result_t<read_and_inc_fn, I&>,
                        std::iter_reference_t<I>
                    >,
                    "tag_invoke(uc::read_and_inc, I&) must return "
                    "std::iter_reference_t<I>"
                );
                return uc::tag_invoke(*this, cur);
            }
            else {
                std::iter_reference_t<I> result{ *cur };
                ++cur;
                return result;
            }
        }
    };
    export
    constexpr read_and_inc_fn read_and_inc{};

    struct dec_and_read_fn{
        template<std::bidirectional_iterator I>
        constexpr std::iter_reference_t<I>
        operator()(I& cur) const {
            if constexpr (tag_invocable<dec_and_read_fn, I&>) {
                static_assert(
                    std::same_as<
                        tag_invoke_result_t<dec_and_read_fn, I&>,
                        std::iter_reference_t<I>
                    >,
                    "tag_invoke(uc::dec_and_read, I&) must return "
                    "std::iter_reference_t<I>"
                );
                return uc::tag_invoke(*this, cur);
            }
            else {
                --cur;
                return *cur;
            }
        }
    };
    export
    constexpr dec_and_read_fn dec_and_read{};

    export
    struct backward_tag;
    export
    struct forward_tag{
        constexpr operator bool() const noexcept {
            return true;
        }
        constexpr backward_tag operator!() const noexcept;
    };
    export
    struct backward_tag {
        constexpr operator bool() const noexcept {
            return false;
        }
        constexpr forward_tag operator!() const noexcept;
    };

    constexpr backward_tag
    forward_tag::operator!() const noexcept {
        return backward_tag{};
    }
    constexpr forward_tag
    backward_tag::operator!() const noexcept {
        return forward_tag{};
    }

    export
    template<typename T>
    concept direction_tag =
        std::is_same_v<T, forward_tag> ||
        std::is_same_v<T, backward_tag>;

    export
    template<typename I, typename S, typename Dir>
    concept advancable =
        direction_tag<Dir> &&
        requires(Dir dir) {
            requires (
                dir ?
                (
                    std::input_iterator<I> &&
                    std::sentinel_for<S, I>
                ) : (
                    std::bidirectional_iterator<I> &&
                    std::is_same_v<I, S>
                )
            );
        };

    export
    template<typename I>
    struct advance_while_result{
        I pos;
        bool completion_flag;
    };

    export
    template<typename P, typename I>
    concept indirect_weak_predicate =
        std::indirectly_readable<I> &&
        weak_predicate<P, std::iter_reference_t<I>>;

    struct advance_while_fn{
        template<typename I, typename S, typename P, typename Dir = forward_tag>
        requires
            advancable<I, S, Dir> &&
            indirect_weak_predicate<P, I>
        constexpr advance_while_result<I>
        operator()(I first, S last, P pred, Dir dir = {}) const {
            if constexpr (tag_invocable<advance_while_fn, I, S, P, Dir>) {
                static_assert(
                    std::same_as<
                        tag_invoke_result_t<advance_while_fn, I, S, P, Dir>,
                        advance_while_result<I>
                    >,
                    "tag_invoke(uc::advance_while, I, S, P, Dir) must return "
                    "uc::advance_while_result<I>"
                );
                return uc::tag_invoke(
                    *this,
                    std::move(first),
                    std::move(last),
                    std::move(pred),
                    std::move(dir)
                );
            }
            else {
                return default_impl(
                    std::move(first),
                    std::move(last),
                    std::move(pred),
                    std::move(dir)
                );
            }
        }

    private:
        template<typename I, typename S, typename P, typename Dir>
        static constexpr advance_while_result<I>
        default_impl(I first, S last, P pred, Dir dir) {
            if constexpr (segmented_iterator<I> && std::is_same_v<I, S>) {
                using tr = segmented_iterator_traits<I>;
                if constexpr (dir) {
                    auto cur_seg = tr::segment(first);
                    auto last_seg = tr::segment(last);

                    if (cur_seg == last_seg) {
                        auto [local, flag] = advance_while_fn{}(
                            tr::local(first), tr::local(last),
                            std::move(pred), forward_tag{}
                        );
                        return {
                            tr::compose(std::move(cur_seg), std::move(local)),
                            flag
                        };
                    }

                    {
                        auto [local, flag] = advance_while_fn{}(
                            tr::local(first), tr::end(cur_seg),
                            std::ref(pred), forward_tag{}
                        );
                        if (!flag) {
                            return {
                                tr::compose(std::move(cur_seg), std::move(local)),
                                false
                            };
                        }
                        ++cur_seg;
                    }

                    while (cur_seg != last_seg) {
                        auto [local, flag] = advance_while_fn{}(
                            tr::begin(cur_seg), tr::end(cur_seg),
                            std::ref(pred), forward_tag{}
                        );
                        if (!flag) {
                            return {
                                tr::compose(std::move(cur_seg), std::move(local)),
                                false
                            };
                        }
                        ++cur_seg;
                    }

                    auto [local, flag] = advance_while_fn{}(
                        tr::begin(cur_seg), tr::local(last),
                        std::move(pred), forward_tag{}
                    );
                    return {
                        tr::compose(std::move(cur_seg), std::move(local)),
                        flag
                    };
                }
                else {
                    auto cur_seg = tr::segment(last);
                    auto first_seg = tr::segment(first);

                    if (first_seg == cur_seg) {
                        auto [local, flag] = advance_while_fn{}(
                            tr::local(first), tr::local(last),
                            std::move(pred), backward_tag{}
                        );
                        return {
                            tr::compose(std::move(cur_seg), std::move(local)),
                            flag
                        };
                    }

                    {
                        auto [local, flag] = advance_while_fn{}(
                            tr::begin(cur_seg), tr::local(last),
                            std::ref(pred), backward_tag{}
                        );
                        if (!flag) {
                            return {
                                tr::compose(std::move(cur_seg), std::move(local)),
                                false
                            };
                        }
                        --cur_seg;
                    }

                    while (first_seg != cur_seg) {
                        auto [local, flag] = advance_while_fn{}(
                            tr::begin(cur_seg), tr::end(cur_seg),
                            std::ref(pred), backward_tag{}
                        );
                        if (!flag) {
                            return {
                                tr::compose(std::move(cur_seg), std::move(local)),
                                false
                            };
                        }
                        --cur_seg;
                    }

                    auto [local, flag] = advance_while_fn{}(
                        tr::local(first), tr::end(cur_seg),
                        std::move(pred), backward_tag{}
                    );
                    return {
                        tr::compose(std::move(cur_seg), std::move(local)),
                        flag
                    };
                }
            }
            else {
                if constexpr (dir) {
                    while(first != last) {
                        if (!std::invoke(pred, *first)) {
                            return { std::move(first), false };
                        }
                        ++first;
                    }
                    return { std::move(first), true };
                }
                else {
                    while(first != last) {
                        --last;
                        if (!std::invoke(pred, *last)) {
                            return { std::move(last), false };
                        }
                    }
                    return { std::move(last), true };
                }
            }
        }
    };
    export
    constexpr advance_while_fn advance_while{};

    struct next_fn {
        template<std::input_or_output_iterator I, std::sentinel_for<I> S>
        constexpr I
        operator()(I iter, S bound) const {
            if constexpr (tag_invocable<next_fn, I, S>) {
                static_assert(
                    std::same_as<
                        tag_invoke_result_t<next_fn, I, S>,
                        std::decay_t<I>
                    >,
                    "tag_invoke(uc::next, I, S) must return I"
                );
                return uc::tag_invoke(*this, std::move(iter), std::move(bound));
            }
            else {
                return std::ranges::next(std::move(iter), std::move(bound));
            }
        }
    };
    export
    constexpr next_fn next{};
}
